#include "Bot.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <stdexcept>

using namespace feather;
namespace {
void check(bool condition,const char* why) { if (!condition) throw std::runtime_error(why); }
bool close(double a,double b,double tol=1e-7) { return std::abs(a-b)<tol; }
bool emitted(const Match& game,EventKind kind,Side side) {
    return std::any_of(game.events().begin(),game.events().end(),
        [=](const Event& event){return event.kind==kind && event.side==side;});
}
Intent stroke(const Match& game,Side side,Shot shot,Action action) {
    Intent input;
    input.shot=shot;
    input.aim=game.defaultAim(side,shot);
    input.action=action;
    return input;
}
void serve(Match& game) {
    check(game.state().phase==Phase::Serve,"expected serve");
    std::array<Intent,2> inputs{};
    inputs[index(game.state().server)].action=Action::Swing;
    game.tick(inputs);
    check(game.state().phase==Phase::Rally && game.state().serviceFlight,"failed to serve");
}
void rulePlayability(const std::string& source) {
    const auto withRule=[&](const std::string& key,const std::string& value) {
        auto fixture=source;
        const auto prefix="\n"+key+"=";
        const auto line=fixture.find(prefix);
        check(line!=std::string::npos,"rule fixture key is missing");
        const auto start=line+prefix.size();
        const auto end=fixture.find('\n',start);
        check(end!=std::string::npos,"rule fixture line is incomplete");
        fixture.replace(start,end-start,value);
        return fixture;
    };
    Rules loaded;
    loaded.serveAngle=50;
    loaded.windSpeed=1.7;
    std::string error;
    check(!readRules(withRule("serveAngle","5"),loaded,error) && error.find("serveAngle")!=std::string::npos,
        "rules accepted a serve that hits the net");
    check(!readRules(withRule("windSpeed","0"),loaded,error) && error.find("windSpeed")!=std::string::npos,
        "rules accepted a Wind blessing that prevents running");
    check(loaded.serveAngle==50 && loaded.windSpeed==1.7,"invalid rules changed the loaded configuration");
    check(readRules(withRule("windSpeed","1"),loaded,error) && loaded.windSpeed==1,
        "neutral Wind speed should load");
    std::cout<<"PASS rules reject unplayable serve and Wind settings\n";
}
void physics(const Rules& r) {
    std::array<Forecast,5> paths;
    const std::array<Vec,5> starts={Vec{-4,0,2.45},Vec{-2,0,2.70},Vec{-3,0,2.40},Vec{-2,0,2.25},Vec{-0.65,0,1.55}};
    for (int i=0;i<5;++i) {
        const auto& p=r.shots[i]; Vec from=starts[i];
        Vec aim{p.targetDepth,0,0};
        Vec velocity=i==index(Shot::Smash) ? attackVelocity(r,from,aim,p.angle,r.smashSpeed)
                                          : launchVelocity(r,from,aim,p.angle,p.minSpeed,p.maxSpeed);
        Ball initial{from,velocity};
        auto& f=paths[i]; f=predict(r,initial);
        std::cout<<"shot "<<i<<": speed="<<initial.vel.size()<<" m/s apex="<<f.apex<<" m net="<<f.netZ
                 <<" m landing="<<f.landing.x<<" m time="<<f.duration<<" s\n";
        check(f.end==Contact::Ground && std::abs(f.landing.x-p.targetDepth)<0.09,"shot missed reference target");
        check(f.netZ>r.netCentre,"reference shot did not clear the net");
        for (double fps : {30.,60.,120.}) {
            Ball b=initial; FixedClock clock; Contact end=Contact::None; double age=0;
            for (int frame=0;frame<fps*r.maxFlight && end==Contact::None;++frame)
                clock.frame(1/fps,r.hz,[&](bool){
                    if (end!=Contact::None) return;
                    auto hit=advance(r,b,1/r.hz); age+=hit.fraction/r.hz;
                    if (hit.kind==Contact::Net || hit.kind==Contact::Ground) end=hit.kind;
                });
            check(end==f.end && (b.pos-f.landing).size()<1e-8 && close(age,f.duration),"forecast/render cadence mismatch");
        }
    }
    check(paths[0].apex>paths[2].apex+1 && paths[0].duration>paths[3].duration,"clear lacks height and recovery time");
    check(paths[1].duration<paths[3].duration*.65 && paths[4].landing.x<paths[2].landing.x,"attack/net profiles overlap");
    Ball face{{-0.18,0,1},{110,0,-1}}; check(advance(r,face,1/r.hz).kind==Contact::Net && face.pos.x<0,"fast net tunnelling");
    Ball low{{-0.05,0,0.07},{10,0,0}};
    check(advance(r,low,1/r.hz).kind==Contact::Net && low.pos.z<0.1,
        "fixture did not reproduce net contact below the old landing sound cutoff");
    Ball floor{{3,0,0.08},{9,0,-89}}; check(advance(r,floor,1/r.hz).kind==Contact::Ground && close(floor.pos.z,r.radius),"fast ground tunnelling");
    Ball graze{{-0.12,0,r.netCentre+0.015},{24,0,-0.1}};
    const auto tape=predict(r,graze);
    check(tape.clippedTape && tape.end==Contact::Ground && tape.landing.x>0 && inCourt(r,tape.landing),
        "legal grazing shot ended at tape");
    for (Side hitter : { Side::Near, Side::Far }) {
        const double direction=forward(hitter);
        const Ball slow{{-direction*0.05,0,r.netCentre+0.020},{direction*0.25,0,0}};
        const auto caught=predict(r,slow);
        check(caught.clippedTape && caught.end==Contact::Net,"slow grazing shot tunneled through the net");
        check(caught.landing.x*direction<0 && close(caught.landing.z,r.netCentre-r.tapeBand),
            "slow grazing shot stopped past the net entry side");
        State rallied;
        rallied.last=hitter;
        const auto result=judge(r,rallied,caught.end,caught.landing);
        check(result.reason==Fault::Net && result.winner==other(hitter),"stranded shuttle gave the hitter a point");
    }
    Ball wide{{-0.18,r.netWidth+r.radius+0.02,1},{110,0,0}};
    check(advance(r,wide,1/r.hz).kind==Contact::None,"infinite net outside court");
    check(inCourt(r,{r.halfLength,-r.halfWidth,0}) && !inCourt(r,{r.halfLength+0.001,0,0}),"line ruling");
    State state; state.last=Side::Near;
    check(judge(r,state,Contact::Ground,{1,0,0}).winner==Side::Near,"legal point");
    check(judge(r,state,Contact::Ground,{r.halfLength+0.01,0,0}).winner==Side::Far,"out point");
    check(judge(r,state,Contact::Net,{0,0,1}).winner==Side::Far,"net point");
    check(judge(r,state,Contact::Ground,{-2,0,0}).reason==Fault::WrongSide,"wrong half");
    state.serviceFlight=true; state.serviceY=1;
    check(judge(r,state,Contact::Ground,{3,0.1,0}).reason==Fault::ServiceBox,"wrong service diagonal");
    check(judge(r,state,Contact::Ground,{r.serviceLine,0,0}).winner==Side::Near,"service lines");
    FixedClock clock;
    int steps=0;
    for (double dt : {0.006,0.010,0.030,0.002,0.024,0.028}) clock.frame(dt,r.hz,[&](bool){++steps;});
    check(steps==static_cast<int>(.1*r.hz),"fractional frame time was lost");
    std::cout<<"PASS flight, cadence, sweep, tape and court rulings\n";
}

void inputBoundary(const Rules& r) {
    Match game(r,1);
    serve(game);
    constexpr double frameDuration=0.1;
    while (game.state().phase==Phase::Rally &&
           (game.forecast().duration-game.state().flightTime>=0.095 ||
            !game.reachable(Side::Far,game.state().ball.pos))) {
        game.tick({});
    }
    check(game.state().phase==Phase::Rally,"missing late input fixture");
    const auto press=stroke(game,Side::Far,Shot::Clear,Action::Swing);
    Match onTime=game;
    FixedClock regularClock;
    regularClock.frame(1/r.hz,r.hz,[&](bool newest) {
        onTime.tick({Intent{},newest ? press : Intent{}});
    });
    check(onTime.state().last==Side::Far,"input at the normal frame boundary was not consumed");

    FixedClock lateClock;
    int samples=0;
    lateClock.frame(frameDuration,r.hz,[&](bool newest) {
        if (newest) ++samples;
        game.tick({Intent{},newest ? press : Intent{}});
    });
    check(samples==1,"late input was sampled more than once");
    check(game.state().phase==Phase::Point && game.state().score[0]==1 && game.state().strokes==1,
        "late press was applied to an earlier catch-up step");

    FixedClock backlog;
    samples=0;
    backlog.frame(1.1,r.hz,[&](bool newest) { if (newest) ++samples; });
    check(samples==0,"input was consumed before the step budget caught up");
    backlog.frame(0,r.hz,[&](bool newest) { if (newest) ++samples; });
    check(samples==1,"pending input was not consumed after clearing the backlog");
    std::cout<<"PASS frame input boundary, late rally press, and catch-up budget\n";
}

void tapeCue(const Rules& base) {
    auto rules=base;
    rules.serveAngle=12.7;
    const double netFace=rules.radius+rules.netThickness*0.5;
    Match game(rules,1);
    serve(game);
    bool sawTape=false;
    for (int step=0;step<rules.hz*rules.maxFlight && game.state().phase==Phase::Rally && !sawTape;++step) {
        game.tick({});
        const auto event=std::find_if(game.events().begin(),game.events().end(),
            [](const Event& cue){return cue.kind==EventKind::Tape;});
        if (event==game.events().end()) continue;
        sawTape=true;
        check(close(event->position.x,-netFace) && event->position.y>0.2,
            "tape cue did not retain the swept impact position");
        check(game.state().ball.pos.x>event->position.x && event->velocity.x>0,
            "tape cue did not capture the moving shuttle before the remaining step");
    }
    check(sawTape,"serve fixture did not graze the tape");

    const Ball low{{-netFace,0,rules.netCentre-rules.tapeBand+1e-6},{0.25,0,0}};
    const auto stopped=predict(rules,low);
    check(stopped.end==Contact::Net && stopped.clippedTape,
        "tape clip was lost when the net also stopped play in the same step");
    std::cout<<"PASS tape cues retain the collision sample and same-step net faults\n";
}

struct TimingCases {
    Match early, centre, late, outsideReach;
};
TimingCases timingCases(const Rules& r) {
    Match game(r,41);
    serve(game);
    std::optional<Match> early, centre, late, dash;
    for (int step=0;game.state().phase==Phase::Rally && step<r.hz*r.maxFlight;++step) {
        const auto& s=game.state();
        const auto& far=s.players[1];
        const Vec sweet=far.pos+Vec{-r.racketLead,0,r.sweetHeight};
        double offset=game.idealTime(Side::Far,s.flightTime)-s.flightTime;
        if (game.reachable(Side::Far,s.ball.pos)) {
            if (!early && offset>r.counterWindow+0.012) early=game;
            if (!centre && game.counterReady(Side::Far) && std::abs(offset)<.022) centre=game;
            if (!late && offset<-r.counterWindow-0.012) late=game;
        }
        double gap=(s.ball.pos-sweet).flatSize()-game.reach(Side::Far);
        if (!dash && s.ball.pos.x>0 && s.ball.pos.z>r.reachLow && s.ball.pos.z<r.reachHigh &&
            gap>.07 && gap<r.dashReach-.06) dash=game;
        game.tick({});
    }
    check(early.has_value(),"no early timing fixture");
    check(centre.has_value(),"no precise timing fixture");
    check(late.has_value(),"no late timing fixture");
    check(dash.has_value(),"no dash timing fixture");
    return { *early,*centre,*late,*dash };
}

void checkPointCue(const Match& game,Contact contact,Fault fault,Side winner) {
    const auto& s=game.state();
    check(s.phase==Phase::Point && s.fault==fault && s.pointWinner==winner,"unexpected point ruling");
    const auto& events=game.events();
    const auto isPoint=[](const Event& event){return event.kind==EventKind::Point;};
    check(std::count_if(events.begin(),events.end(),isPoint)==1,"expected one point cue");
    const auto& event=*std::find_if(events.begin(),events.end(),isPoint);
    check(event.side==winner && event.pointContact==contact,"point cue reported the wrong contact or winner");
    check((event.position-s.ball.pos).size()<1e-8 && (event.velocity-s.ball.vel).size()<1e-8,
        "point cue did not capture the final shuttle transform");
}

void pointCues(const Rules& r) {
    const auto finishFlight=[](Match& game) {
        const auto& rules=game.rules();
        for (int step=0;step<=rules.hz*rules.maxFlight && game.state().phase==Phase::Rally;++step)
            game.tick({});
    };

    Match inside(r,41);
    serve(inside);
    finishFlight(inside);
    checkPointCue(inside,Contact::Ground,Fault::Inside,Side::Near);

    auto netRules=r;
    netRules.serveAngle=5;
    Match net(netRules,41);
    serve(net);
    finishFlight(net);
    checkPointCue(net,Contact::Net,Fault::Net,Side::Far);

    auto timeoutRules=r;
    timeoutRules.hz=60;
    timeoutRules.drag=0;
    timeoutRules.maxFlight=3;
    timeoutRules.weakError=0;
    timeoutRules.shots[index(Shot::Clear)].angle=80;
    Match timeout(timeoutRules,41);
    serve(timeout);
    for (int step=0;step<=timeoutRules.hz*timeoutRules.maxFlight && timeout.state().phase==Phase::Rally;++step) {
        if (timeout.counterReady(Side::Far)) break;
        timeout.tick({});
    }
    auto clear=stroke(timeout,Side::Far,Shot::Clear,Action::Counter);
    clear.aim.x=-r.halfLength;
    timeout.tick({Intent{},clear});
    const auto& forecast=timeout.forecast();
    check(timeout.state().last==Side::Far && forecast.end==Contact::None,"fixture did not produce a long return");
    check(forecast.samples.size()==181,"forecast did not use the 3-second flight limit");
    // A return already integrates one step in the tick that hits the shuttle.
    for (size_t sample=2;sample<forecast.samples.size();++sample) {
        check(timeout.state().phase==Phase::Rally,"flight ended before the final predicted step");
        timeout.tick({});
    }
    check(timeout.state().phase==Phase::Point,"flight exceeded the final predicted step");
    checkPointCue(timeout,Contact::None,Fault::Out,Side::Near);
    check(close(timeout.state().flightTime,forecast.duration) && (timeout.state().ball.pos-forecast.landing).size()<1e-8,
        "flight timeout did not match the predicted position and time");
    check(timeout.state().ball.pos.z>r.radius,"timed-out shot already reached the floor");
    std::cout<<"PASS point cues distinguish ground, net and flight timeout on the predicted step\n";
}

void combat(const Rules& r) {
    auto [early,centre,late,outside]=timingCases(r);
    auto counter=stroke(centre,Side::Far,Shot::Drive,Action::Counter);
    Match plain=centre;
    auto normal=counter;
    normal.action=Action::Swing;
    plain.tick({Intent{},normal});
    centre.tick({Intent{},counter});
    check(emitted(centre,EventKind::Perfect,Side::Far) && !emitted(plain,EventKind::Perfect,Side::Far),"precise click did not convert");
    check(centre.state().last==Side::Far && !centre.state().serviceFlight,"counter did not change possession");
    check(close(centre.state().players[1].ap-plain.state().players[1].ap,r.counterAP),"wrong counter AP payout");
    check(plain.state().players[0].balance-centre.state().players[0].balance>r.counterPressure-.1,"counter pressure missing");
    check(centre.speed(Side::Near)<plain.speed(Side::Near),"balance loss did not affect movement");
    check(centre.state().score==plain.state().score,"counter directly changed score");

    for (auto* earlyOrLate : {&early,&late}) {
        earlyOrLate->tick({Intent{},counter});
        check(!emitted(*earlyOrLate,EventKind::Perfect,Side::Far) &&
            emitted(*earlyOrLate,EventKind::Rescue,Side::Far),"counter timing edge accepted");
    }

    Match denied=outside;
    auto lunge=stroke(outside,Side::Far,Shot::Clear,Action::Swing);
    lunge.move=(outside.state().ball.pos-outside.state().players[1].pos).flat().unit();
    denied.tick({Intent{},lunge});
    lunge.dash=true;
    double stamina=outside.state().players[1].stamina;
    outside.tick({Intent{},lunge});
    check(denied.state().last==Side::Near,"swing hit outside ordinary reach");
    check(emitted(outside,EventKind::Dash,Side::Far) && emitted(outside,EventKind::DashRescue,Side::Far),"dash did not extend reach");
    check(outside.state().players[1].stamina<stamina-r.dashCost && outside.speed(Side::Far)<denied.speed(Side::Far),
        "dash did not cost stamina or reduce subsequent running speed");

    Match noAP=plain;
    auto cast=stroke(noAP,Side::Near,Shot::Clear,Action::Skill);
    noAP.tick({cast,{}});
    check(emitted(noAP,EventKind::NeedAP,Side::Near) && noAP.state().last==Side::Far,"unfunded skill changed play");
    std::cout<<"PASS precise counter, early and late windows, pressure, dash reach, stamina and AP guard\n";
}

void dashContactOnLastStep(const Rules& r) {
    Match game(r,41);
    serve(game);
    for (int step=0;step<137;++step) game.tick({});
    Intent dash;
    dash.move={-1,1,0};
    dash.dash=true;
    game.tick({Intent{},dash});

    const double dt=1/r.hz;
    while (game.state().phase==Phase::Rally && game.state().players[1].dashLeft>dt) game.tick({});
    const auto& far=game.state().players[index(Side::Far)];
    check(game.state().phase==Phase::Rally && far.dashLeft>0,"fixture did not reach the final dash step");
    game.tick({Intent{},stroke(game,Side::Far,Shot::Drive,Action::Swing)});
    check(close(far.velocity.flatSize(),r.dashSpeed),"fixture did not move at dash speed");
    check(emitted(game,EventKind::DashRescue,Side::Far),"dash reach expired before the last step's swing");
    check(far.dashLeft==0,"dash reach carried over into the next step");
    std::cout<<"PASS dash reach lasts through the final movement step\n";
}

void botLeavesWideShot(const Rules& r) {
    Match game=timingCases(r).centre;
    auto wide=stroke(game,Side::Far,Shot::Clear,Action::Counter);
    wide.aim.y=r.halfWidth+r.runOff;
    game.tick({Intent{},wide});
    const auto& flight=game.forecast();
    check(game.state().last==Side::Far && flight.end==Contact::Ground &&
        flight.landing.y>r.halfWidth+r.botAimError,"fixture did not produce a clearly wide return");
    Bot near(Side::Near,1);
    for (int step=0;step<r.hz*r.maxFlight && game.state().phase==Phase::Rally;++step) {
        const auto input=near.think(game,Difficulty::Standard);
        check(!input.dash && input.action==Action::None,"AI tried to play a clearly wide return");
        check(input.move.y*game.state().players[index(Side::Near)].pos.y<=0,"AI moved outward to chase a wide return");
        game.tick({input,Intent{}});
    }
    check(game.state().phase==Phase::Point && game.state().score[index(Side::Near)]==1 && game.state().fault==Fault::Out,
        "wide return did not score for the receiver");
    checkPointCue(game,Contact::Ground,Fault::Out,Side::Near);
    std::cout<<"PASS AI recovers toward centre on a clearly wide return\n";
}

void botDashCooldown(const Rules& base) {
    auto rules=base;
    rules.dashCooldown=20;
    rules.dashDuration=.24;
    rules.dashReach=2;
    Match game(rules,2);
    Bot near(Side::Near,103),far(Side::Far,213);
    int dashes=0;
    for (int step=0;step<150*rules.hz;++step) {
        const auto phase=game.state().phase;
        if (phase==Phase::Won || phase==Phase::Lost) break;
        if (phase==Phase::Blessing) {
            check(game.choose(Blessing::Wind),"could not continue dash fixture");
            continue;
        }
        const std::array<Intent,2> inputs{
            near.think(game,Difficulty::Hard),far.think(game,Difficulty::Easy)
        };
        game.tick(inputs);
        for (Side side : {Side::Near,Side::Far}) {
            if (inputs[index(side)].dash) {
                check(emitted(game,EventKind::Dash,side),"AI requested a dash that the match refused");
                ++dashes;
            }
        }
    }
    check(dashes>0,"dash fixture produced no dashes");
    std::cout<<"PASS AI dash requests respect the match cooldown\n";
}

void botSwingCooldown(const Rules& base) {
    auto rules=base;
    rules.swingRecovery=2;
    Match game(rules,1);
    Bot near(Side::Near,102),far(Side::Far,212);
    unsigned delayedReturn=0;
    bool returnedAfterCooldown=false;
    for (int step=0;step<80*rules.hz && !returnedAfterCooldown;++step) {
        const auto& s=game.state();
        if (s.phase==Phase::Won || s.phase==Phase::Lost) break;
        if (s.phase==Phase::Blessing) {
            check(game.choose(Blessing::Thunder),"could not continue swing cooldown fixture");
            continue;
        }
        const bool rally=s.phase==Phase::Rally;
        const auto& receiver=s.players[index(Side::Near)];
        const std::array<Intent,2> inputs{near.think(game,Difficulty::Hard),far.think(game,Difficulty::Standard)};
        if (rally && receiver.swingLock>0 && receiver.swingLock<=1/rules.hz && inputs[0].action!=Action::None)
            delayedReturn=s.flightId;
        game.tick(inputs);
        if (!rally) continue;
        for (Side side:{Side::Near,Side::Far}) {
            if (inputs[index(side)].action!=Action::None)
                check(emitted(game,EventKind::Windup,side),"AI attempted a swing before recovery ended");
        }
        if (delayedReturn && s.flightId==delayedReturn+1 && s.last==Side::Near) returnedAfterCooldown=true;
    }
    check(returnedAfterCooldown,"AI did not return the waiting shuttle when recovery ended");
    std::cout<<"PASS AI waits for swing recovery and returns the same shuttle\n";
}

Match unlockBoss(const Rules& r) {
    Match game(r,1);
    Bot near(Side::Near,102),far(Side::Far,212);
    for (int step=0;step<r.hz*240;++step) {
        game.tick({near.think(game,Difficulty::Hard),far.think(game,Difficulty::Easy)});
        if (game.state().phase==Phase::Blessing) return game;
        if (game.state().phase==Phase::Lost) break;
    }
    throw std::runtime_error("could not unlock blessing fixture");
}

void blessings(const Rules& r) {
    const Match selection=unlockBoss(r);
    Match mirror=selection, thunder=selection, wind=selection;
    check(mirror.choose(Blessing::Mirror) && thunder.choose(Blessing::Thunder) && wind.choose(Blessing::Wind),
        "missing blessing");
    check(close(wind.speed(Side::Near),mirror.speed(Side::Near)*r.windSpeed) &&
        close(wind.speed(Side::Far),mirror.speed(Side::Far)),"wind failed to change only player movement");
    Bot near(Side::Near,302),far(Side::Far,412);
    for (int step=0;step<r.hz*120;++step) {
        if (mirror.counterReady(Side::Near)) {
            const auto counter=stroke(mirror,Side::Near,Shot::Clear,Action::Counter);
            const auto drive=stroke(mirror,Side::Near,Shot::Drive,Action::Swing);
            Match noMirror=thunder, noThunder=mirror;
            mirror.tick({counter,Intent{}});
            noMirror.tick({counter,Intent{}});
            thunder.tick({drive,Intent{}});
            noThunder.tick({drive,Intent{}});
            check(emitted(mirror,EventKind::Perfect,Side::Near) && emitted(noMirror,EventKind::Perfect,Side::Near) &&
                close(mirror.state().players[0].ap-noMirror.state().players[0].ap,r.counterAP*(r.mirrorGain-1)),
                "mirror failed to increase AP gain");
            check(emitted(thunder,EventKind::Hit,Side::Near) && emitted(noThunder,EventKind::Hit,Side::Near) &&
                thunder.state().players[1].balance+1<noThunder.state().players[1].balance,"thunder failed to increase pressure");
            check(thunder.state().score==noThunder.state().score,"blessing granted an unearned point");
            std::cout<<"PASS wind movement, thunder pressure and mirror AP on matched inputs\n";
            return;
        }
        auto a=near.think(mirror,Difficulty::Hard);
        auto b=far.think(mirror,Difficulty::Easy);
        if (mirror.state().phase==Phase::Rally) a.action=Action::None;
        mirror.tick({a,b});
        thunder.tick({a,b});
    }
    throw std::runtime_error("no blessing counter fixture");
}

Side untouchedPoint(Match& game) {
    for (int step=0;step<game.rules().hz*game.rules().maxFlight;++step) {
        if (game.state().phase==Phase::Point) return game.state().pointWinner;
        game.tick({});
    }
    throw std::runtime_error("forked rally did not end");
}

bool sameReplyChangesWinner(Match regular,Match power,Side hitter,Bot defender) {
    const auto& r=regular.rules();
    Side receiver=other(hitter);
    for (int step=0;regular.state().phase==Phase::Rally && step<r.hz*r.maxFlight;++step) {
        std::array<Intent,2> inputs{};
        auto& intent=inputs[index(receiver)];
        intent=defender.think(regular);
        intent.action=Action::None;
        if (regular.reachable(receiver,regular.state().ball.pos) &&
            (power.state().phase==Phase::Point || !power.reachable(receiver,power.state().ball.pos))) {
            Match reply=regular, fastReply=power;
            intent.shot=Shot::Clear;
            intent.aim=regular.defaultAim(receiver,Shot::Clear);
            intent.action=Action::Swing;
            reply.tick(inputs);
            // Check identical movement and the same button press in both histories.
            if (fastReply.state().phase==Phase::Rally) {
                fastReply.tick(inputs);
                if (fastReply.state().phase==Phase::Rally) {
                    for (int i=0;fastReply.state().last==hitter && fastReply.state().phase==Phase::Rally &&
                        i<r.swingBuffer*r.hz+2;++i) {
                        auto motion=inputs;
                        motion[index(receiver)].action=Action::None;
                        motion[index(receiver)].dash=false;
                        fastReply.tick(motion);
                    }
                }
            }
            if (reply.state().last==receiver && fastReply.state().last==hitter &&
                untouchedPoint(reply)==receiver && untouchedPoint(fastReply)==hitter) return true;
            intent.action=Action::None;
        }
        regular.tick(inputs);
        if (power.state().phase==Phase::Rally) power.tick(inputs);
    }
    return false;
}

void skillOutcome(const Rules& r) {
    int legalComparisons=0;
    for (unsigned seed=1;seed<=8;++seed) {
        Match game(r,seed);
        Bot near(Side::Near,seed+101),far(Side::Far,seed+211);
        for (int step=0;step<r.hz*240;++step) {
            const auto& s=game.state();
            if (s.phase==Phase::Blessing || s.phase==Phase::Won || s.phase==Phase::Lost) break;
            auto a=near.think(game);
            auto b=far.think(game);
            const Side hitter=other(s.last);
            const auto& player=s.players[index(hitter)];
            if (step%4==0 && s.phase==Phase::Rally && player.ap>=r.skillCost && player.swingLock==0 &&
                game.reachable(hitter,s.ball.pos) && s.ball.pos.z>r.netCentre+.40 && std::abs(s.ball.pos.x)<4.0) {
              for (double depth : {.66,.83,.96}) {
                Match power=game, regular=game;
                auto command=stroke(game,hitter,Shot::Smash,Action::Swing);
                command.aim={forward(hitter)*r.halfLength*depth,s.players[index(s.last)].pos.y*.60,0};
                std::array<Intent,2> inputs{};
                inputs[index(hitter)]=command;
                regular.tick(inputs);
                inputs[index(hitter)].action=Action::Skill;
                power.tick(inputs);
                if (emitted(power,EventKind::Skill,hitter) && emitted(regular,EventKind::Hit,hitter) &&
                    power.forecast().end==Contact::Ground && regular.forecast().end==Contact::Ground &&
                    !power.forecast().clippedTape && !regular.forecast().clippedTape &&
                    judge(r,power.state(),Contact::Ground,power.forecast().landing).winner==hitter &&
                    judge(r,regular.state(),Contact::Ground,regular.forecast().landing).winner==hitter) {
                    check(power.state().ball.vel.size()>regular.state().ball.vel.size()*1.2 &&
                        power.forecast().duration<regular.forecast().duration &&
                        (power.forecast().landing-regular.forecast().landing).flatSize()>.15,"skill failed to change path");
                    check(close(player.ap-power.state().players[index(hitter)].ap,r.skillCost) &&
                        power.state().score==regular.state().score,"skill AP or scoring");
                    ++legalComparisons;
                    if (sameReplyChangesWinner(regular,power,hitter,hitter==Side::Near ? far : near)) {
                        std::cout<<"PASS AP skill changed the point winner at seed="<<seed
                                 <<" flight="<<regular.forecast().duration<<" -> "<<power.forecast().duration<<" s\n";
                        return;
                    }
                }
              }
            }
            game.tick({a,b});
        }
    }
    std::cout<<"legal AP comparisons="<<legalComparisons<<"\n";
    throw std::runtime_error("no decisive AP skill fixture");
}
struct Totals {
    int games{}, points{}, maxRally{}, bossChanges{}, losses{}, wins{}, perfect{}, saves{}, skills{}, whiffs{}, dashes{}, attacks{}, rallies{};
    std::array<int,5> shots{};
};
void tournament(const Rules& r,Totals& all,unsigned seed,Difficulty nearLevel,Difficulty farLevel) {
    Match game(r,seed); Bot near(Side::Near,seed+101),far(Side::Far,seed+211);
    std::array<int,2> pointsBefore{};
    bool choiceMade=false;
    for (int i=0;i<static_cast<int>(r.hz*600);++i) {
        auto before=game.state();
        auto a=near.think(game,nearLevel), b=far.think(game,farLevel);
        game.tick({a,b}); auto& s=game.state();
        for (Side side:{Side::Near,Side::Far}) {
            auto& p=s.players[index(side)];
            check(p.stamina>=0 && p.stamina<=100 && p.balance>=0 && p.balance<=100 && p.ap>=0 && p.ap<=100,"meter bounds");
            check(p.pos.x*forward(side)<0,"crossed net");
            if (before.phase==Phase::Rally && s.phase==Phase::Rally)
                check((p.pos-before.players[index(side)].pos).size()<=(std::max(r.dashSpeed,r.runSpeed*r.windSpeed)+1e-6)/r.hz,"unphysical player displacement");
        }
        for (auto e:game.events()) {
            if (e.kind==EventKind::Point) { ++all.points; check(s.score[index(e.side)]==pointsBefore[index(e.side)]+1,"duplicate or missing point"); }
            if (e.kind==EventKind::Perfect) ++all.perfect;
            if (e.kind==EventKind::Rescue || e.kind==EventKind::DashRescue) ++all.saves;
            if (e.kind==EventKind::Skill) {
                ++all.skills;
                check(close(before.players[index(e.side)].ap-s.players[index(e.side)].ap,r.skillCost),"skill AP cost");
                check(e.velocity.size()>r.smashSpeed*.66*r.skillSpeed,"skill failed to increase speed");
            }
            if (e.kind==EventKind::Miss) ++all.whiffs;
            if (e.kind==EventKind::Dash) ++all.dashes;
            if (e.kind==EventKind::BossPhase) { check(s.boss && s.bossPhase2,"invalid boss transition"); ++all.bossChanges; }
            if (e.kind==EventKind::Hit || e.kind==EventKind::Perfect || e.kind==EventKind::Skill ||
                e.kind==EventKind::Rescue || e.kind==EventKind::DashRescue) {
                ++all.shots[index(e.shot)];
                auto mode=e.side==Side::Near ? near.tactic() : far.tactic();
                if (mode==Tactic::Attack) ++all.attacks; else ++all.rallies;
                check(before.ball.pos.x*forward(e.side)<=0 && before.ball.pos.z<=r.reachHigh,"illegal return");
            }
        }
        pointsBefore=s.score;
        all.maxRally=std::max(all.maxRally,static_cast<int>(s.strokes));
        if (s.phase==Phase::Blessing || s.phase==Phase::Won || s.phase==Phase::Lost)
            check(emitted(game,EventKind::MatchEnd,s.pointWinner),"end-of-match transition is missing its cue");
        if (s.phase==Phase::Blessing) {
            check(!choiceMade && !game.choose(Blessing::None),"invalid blessing accepted");
            auto choice=static_cast<Blessing>(1+(seed%3));
            check(game.choose(choice) && !game.choose(choice) && game.state().boss,"bad blessing transition");
            check(game.state().blessing==choice && game.state().score[0]==0 && game.state().score[1]==0,"blessing not carried into fresh boss match");
            pointsBefore={}; choiceMade=true;
        }
        if (s.phase==Phase::Won || s.phase==Phase::Lost) {
            if (s.phase==Phase::Won) ++all.wins; else ++all.losses;
            ++all.games; game.restart(seed);
            check(game.state().phase==Phase::Serve && !game.state().boss && game.state().blessing==Blessing::None &&
                  game.state().score[0]==0 && game.state().players[0].ap==0,"restart leaked prior run");
            return;
        }
    }
    throw std::runtime_error("AI match exceeded 600 simulated seconds");
}
}
int main(int argc,char** argv) {
    try {
        check(argc>=2,"rules file is required");
        std::ifstream file(argv[1]); check(bool(file),"open rules");
        std::string data{std::istreambuf_iterator<char>(file),{}},error;
        Rules r; if (!readRules(data,r,error)) throw std::runtime_error(error);
        Rules invalid;
        check(!readRules(data+"\nhz=0\n",invalid,error) && !readRules("hz=240",invalid,error),"invalid config accepted");
        rulePlayability(data);
        physics(r);
        inputBoundary(r);
        tapeCue(r);
        pointCues(r);
        combat(r);
        dashContactOnLastStep(r);
        botLeavesWideShot(r);
        botDashCooldown(r);
        botSwingCooldown(r);
        blessings(r);
        skillOutcome(r);
        Totals a;
        for (unsigned seed=1;seed<=12;++seed)
            tournament(r,a,seed,seed%2 ? Difficulty::Hard : Difficulty::Easy,seed%2 ? Difficulty::Easy : Difficulty::Hard);
        std::cout<<"runs="<<a.games<<" points="<<a.points<<" longest_rally="<<a.maxRally<<" boss_transitions="<<a.bossChanges
                 <<" expedition_wins="<<a.wins<<" losses="<<a.losses<<" perfect="<<a.perfect<<" rescues="<<a.saves<<" skills="<<a.skills
                 <<" misses="<<a.whiffs<<" dashes="<<a.dashes<<" attacks="<<a.attacks<<" rallies="<<a.rallies<<"\n";
        std::cout<<"AI stroke counts [clear smash drop drive net]"; for(int n:a.shots) std::cout<<" "<<n; std::cout<<"\n";
        check(a.games==12 && a.maxRally>=8 && a.bossChanges>0 && a.losses>0 && a.wins>0 &&
              a.attacks>0 && a.rallies>0 && a.dashes>0 && a.perfect>0 && a.saves>0 && a.skills>0 &&
              std::all_of(a.shots.begin(),a.shots.end(),[](int count){return count>0;}),"tournament coverage");
        std::cout<<"PASS AI, physical movement, scoring, expedition and restart\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL "<<e.what()<<"\n"; return 1; }
}
