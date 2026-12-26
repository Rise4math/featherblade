#include "Match.h"
#include <limits>

namespace feather {
namespace {
double meter(double n) { return bounded(n,0,100); }
double remaining(double n,double dt) { return std::max(0.,n-dt); }
Vec approach(Vec a,Vec b,double distance) {
    auto d=b-a; double n=d.size(); return n<=distance ? b : a+d*(distance/n);
}
Vec sweetSpot(const Rules& r,Side side,const Athlete& a) {
    return a.pos+Vec{forward(side)*r.racketLead,0,r.sweetHeight};
}
}
Decision judge(const Rules& r,const State& s,Contact hit,Vec p) {
    if (hit==Contact::Net) return {other(s.last),Fault::Net};
    if (!inCourt(r,p)) return {other(s.last),Fault::Out};
    if (p.x*forward(s.last)<=0) return {other(s.last),Fault::WrongSide};
    if (s.serviceFlight && (std::abs(p.x)+1e-9<r.serviceLine || p.y*s.serviceY>1e-9))
        return {other(s.last),Fault::ServiceBox};
    return {s.last,Fault::Inside};
}
Match::Match(const Rules& r,uint32_t seed) : cfg(r),rng(seed) { restart(seed); }
void Match::restart(uint32_t seed) {
    unsigned generation=s.flightId;
    s={}; s.flightId=generation+1;
    rng=Random(seed); notices.clear(); setServe(Side::Near);
}
bool Match::choose(Blessing choice) {
    if (s.phase!=Phase::Blessing || (choice!=Blessing::Wind && choice!=Blessing::Thunder && choice!=Blessing::Mirror)) return false;
    s.blessing=choice; s.boss=true; s.bossPhase2=false; s.score={}; s.players={};
    setServe(Side::Near); return true;
}
Vec Match::defaultAim(Side side,Shot shot) const { return {forward(side)*cfg.shots[index(shot)].targetDepth,0,0}; }
Vec Match::serviceTarget() const { return {forward(s.server)*cfg.serveDepth,-s.serviceY,0}; }
void Match::setServe(Side server) {
    s.phase=Phase::Serve; s.phaseTime=0; s.flightTime=0; s.server=server; s.last=server;
    s.strokes=0; s.serviceFlight=false; ++s.flightId; path={};
    double dir=forward(server);
    s.serviceY=dir*(s.score[index(server)]%2==0 ? 1 : -1)*cfg.halfWidth*0.48;
    for (Side side : {Side::Near,Side::Far}) {
        auto& a=s.players[index(side)];
        auto old=a; a={}; a.stamina=old.stamina; a.balance=old.balance; a.ap=old.ap;
        a.pos=side==server ? Vec{-dir*(cfg.serviceLine+0.95),s.serviceY,0} : Vec{dir*cfg.serveDepth,-s.serviceY,0};
    }
    s.ball={s.players[index(server)].pos+Vec{dir*cfg.racketLead,0,cfg.serveHeight},{}};
}
double Match::speed(Side side) const {
    auto& a=s.players[index(side)];
    double wind=side==Side::Near && s.blessing==Blessing::Wind ? cfg.windSpeed : 1;
    return cfg.runSpeed*wind*(1-cfg.fatigueSlow*(1-a.stamina/100))*(1-cfg.imbalanceSlow*(1-a.balance/100));
}
bool Match::canDash(Side side) const {
    const auto& a=s.players[index(side)];
    return s.phase==Phase::Rally && a.dashLock<=1/cfg.hz && a.stamina>=cfg.dashCost;
}
bool Match::canSwing(Side side) const {
    const auto& a=s.players[index(side)];
    return s.phase==Phase::Rally && s.last!=side && a.swingLock<=1/cfg.hz && a.pending==Action::None;
}
double Match::reach(Side side) const {
    auto& a=s.players[index(side)];
    return cfg.reach*(0.82+0.18*a.balance/100)+(a.dashLeft>0 ? cfg.dashReach : 0);
}
bool Match::reachable(Side side,Vec p) const {
    auto& a=s.players[index(side)];
    return p.x*forward(side)<0 && p.z>=cfg.reachLow && p.z<=cfg.reachHigh &&
        (p-sweetSpot(cfg,side,a)).flatSize()<=reach(side);
}
double Match::idealTime(Side side,double around) const {
    Vec ideal=sweetSpot(cfg,side,s.players[index(side)]);
    double best=std::numeric_limits<double>::max(),time=around+cfg.normalWindow*2;
    double horizon=2*cfg.normalWindow;
    auto it=std::lower_bound(path.samples.begin(),path.samples.end(),around-horizon,
        [](const Sample& a,double t){return a.time<t;});
    for (;it!=path.samples.end() && it->time<=around+horizon;++it) {
        if (it->pos.x*forward(side)>0) continue;
        double cost=(it->pos-ideal).size();
        if (cost<best) { best=cost; time=it->time; }
    }
    return time;
}
bool Match::perfectAt(Side side,double pressAt) const {
    auto& player=s.players[index(side)];
    return player.balance>=cfg.counterBalance &&
        (s.ball.pos-sweetSpot(cfg,side,player)).flatSize()<=reach(side)*cfg.counterReach &&
        std::abs(idealTime(side,pressAt)-pressAt)<=cfg.counterWindow;
}
bool Match::counterReady(Side side) const {
    auto& player=s.players[index(side)];
    return s.phase==Phase::Rally && s.last!=side && player.swingLock==0 &&
        reachable(side,s.ball.pos) && perfectAt(side,s.flightTime);
}
void Match::move(Side side,const Intent& input,double dt) {
    auto& a=s.players[index(side)];
    Vec dir=input.move.flat();
    if (dir.size()>1) dir=dir.unit();
    const bool startDash=input.dash && canDash(side);
    a.dashLock=remaining(a.dashLock,dt); a.swingLock=remaining(a.swingLock,dt);
    if (startDash) {
        if (dir.flatSize()<0.05) dir=(s.ball.pos-a.pos).flat().unit();
        if (dir.flatSize()<0.05) dir={forward(side),0,0};
        a.dashDir=dir.unit(); a.dashLeft=cfg.dashDuration; a.dashLock=cfg.dashCooldown;
        a.stamina=meter(a.stamina-cfg.dashCost);
        notices.push_back({EventKind::Dash,side,Shot::Clear,a.pos,a.dashDir*cfg.dashSpeed});
    }
    bool lunging=a.dashLeft>0;
    a.velocity=lunging ? a.dashDir*cfg.dashSpeed : approach(a.velocity,dir*speed(side),cfg.acceleration*dt);
    Vec before=a.pos;
    a.pos=a.pos+a.velocity*dt;
    double back=cfg.halfLength+cfg.runOff;
    a.pos.x=-forward(side)*bounded(-forward(side)*a.pos.x,cfg.netClearance,back);
    a.pos.y=bounded(a.pos.y,-cfg.halfWidth-cfg.runOff,cfg.halfWidth+cfg.runOff);
    a.velocity=(a.pos-before)*(1/dt);
    double effort=bounded(a.velocity.flatSize()/cfg.runSpeed,0,1);
    a.stamina=meter(a.stamina+dt*(cfg.staminaRegen*(1-effort)-cfg.moveDrain*effort));
    double recovery=side==Side::Near && s.blessing==Blessing::Wind ? cfg.windRecovery : 1;
    if (!lunging) a.balance=meter(a.balance+dt*cfg.balanceRegen*recovery*(1-0.55*effort));
}
void Match::send(Side side,Vec velocity,Shot shot,EventKind kind,bool service) {
    s.ball.vel=velocity; s.ball.ignoringTape=false;
    s.last=side; s.phase=Phase::Rally; s.serviceFlight=service; s.flightTime=0;
    flightSteps=0;
    ++s.flightId; ++s.strokes;
    path=predict(cfg,s.ball);
    for (auto& a : s.players) { a.pending=Action::None; a.bufferLeft=0; }
    notices.push_back({kind,side,shot,s.ball.pos,velocity});
}
void Match::returnBall(Side side) {
    auto& a=s.players[index(side)];
    double error=std::abs(idealTime(side,a.pressAt)-a.pressAt);
    double stretch=bounded((s.ball.pos-sweetSpot(cfg,side,a)).flatSize()/reach(side),0,1);
    double timing=1-bounded(error/cfg.normalWindow,0,1);
    double quality=bounded(0.48*timing+0.27*(1-stretch)+0.15*a.balance/100+0.10*a.stamina/100,0,1);
    bool perfect=a.pending==Action::Counter && perfectAt(side,a.pressAt);
    bool skill=a.pending==Action::Skill && a.ap>=cfg.skillCost;
    bool dashRescue=!perfect && !skill && a.dashLeft>0 &&
        (s.ball.pos-sweetSpot(cfg,side,a)).flatSize()>cfg.reach*(0.82+0.18*a.balance/100);
    bool rescue=!perfect && !skill &&
        (quality<cfg.rescueQuality || stretch>cfg.rescueStretch || a.pending==Action::Counter || dashRescue);
    Shot shot=skill ? Shot::Smash : rescue ? Shot::Clear : a.queuedShot;
    const auto& p=cfg.shots[index(shot)];
    Vec aim=a.queuedAim;
    if (rescue) aim.x=forward(side)*cfg.shots[index(Shot::Clear)].targetDepth;
    double scatter=cfg.weakError*(perfect ? 0.05 : 1-quality)*(rescue ? 1.65 : 1);
    aim.x=forward(side)*bounded(aim.x*forward(side)+rng.signedUnit()*scatter,0.1,cfg.halfLength+cfg.runOff);
    aim.y=bounded(aim.y+rng.signedUnit()*scatter,-cfg.halfWidth-cfg.runOff,cfg.halfWidth+cfg.runOff);
    if (skill) aim.x*=cfg.skillDepth;
    double limit=p.maxSpeed*(rescue ? 0.48 : 0.66+0.34*quality);
    double smashSpeed=cfg.smashSpeed*(0.66+0.34*quality);
    Vec v=shot==Shot::Smash
        ? attackVelocity(cfg,s.ball.pos,aim,p.angle-(skill ? cfg.skillAngle : 0),
                         smashSpeed*(skill ? cfg.skillSpeed : 1.))
        : launchVelocity(cfg,s.ball.pos,aim,p.angle,p.minSpeed,std::max(p.minSpeed,limit));
    a.stamina=meter(a.stamina-cfg.swingCost*(1+stretch)*0.5);
    a.balance=meter(a.balance-cfg.stretchCost*stretch*(rescue ? 1.45 : 0.60)+(perfect ? cfg.counterPressure*0.5 : 0));
    double bonus=side==Side::Near && s.blessing==Blessing::Mirror ? cfg.mirrorGain : 1;
    a.ap=meter(skill ? a.ap-cfg.skillCost : a.ap+cfg.rallyAP+(perfect ? cfg.counterAP*bonus : 0));
    auto& receiver=s.players[index(other(side))];
    bool aggressive=shot==Shot::Smash || shot==Shot::Drive;
    double pressure=p.pressure*(0.4+0.6*quality);
    if (aggressive && side==Side::Near && s.blessing==Blessing::Thunder) pressure*=cfg.thunderPressure;
    if (skill) pressure*=cfg.skillPressure;
    receiver.balance=meter(receiver.balance-pressure-(perfect ? cfg.counterPressure : 0));
    EventKind kind=EventKind::Hit;
    if (skill) kind=EventKind::Skill;
    else if (perfect) kind=EventKind::Perfect;
    else if (dashRescue) kind=EventKind::DashRescue;
    else if (rescue) kind=EventKind::Rescue;
    send(side,v,shot,kind);
}
void Match::swing(Side side,const Intent& input,double dt,bool canStart) {
    auto& a=s.players[index(side)];
    if (input.action!=Action::None && canStart) {
        if (input.action==Action::Skill && a.ap<cfg.skillCost) { notices.push_back({EventKind::NeedAP,side}); return; }
        a.pending=input.action; a.queuedShot=input.shot; a.queuedAim=input.aim; a.pressAt=s.flightTime;
        a.bufferLeft=cfg.swingBuffer; a.swingLock=cfg.swingRecovery;
        a.stamina=meter(a.stamina-cfg.swingCost*0.5);
        notices.push_back({EventKind::Windup,side,a.queuedShot,a.pos,a.velocity});
    }
    if (a.pending==Action::None) return;
    if (reachable(side,s.ball.pos)) { returnBall(side); return; }
    a.bufferLeft=remaining(a.bufferLeft,dt);
    if (a.bufferLeft==0) { a.pending=Action::None; notices.push_back({EventKind::Miss,side}); }
}
void Match::scorePoint(Decision d,Contact contact) {
    s.pointWinner=d.winner; s.fault=d.reason; ++s.score[index(d.winner)];
    s.phase=Phase::Point; s.phaseTime=0;
    notices.push_back({EventKind::Point,d.winner,Shot::Clear,s.ball.pos,s.ball.vel,contact});
}
void Match::nextPoint() {
    if (s.score[index(s.pointWinner)]>=cfg.pointsToWin) {
        s.phase=s.pointWinner==Side::Far ? Phase::Lost : s.boss ? Phase::Won : Phase::Blessing;
        s.phaseTime=0; notices.push_back({EventKind::MatchEnd,s.pointWinner}); return;
    }
    if (s.boss && !s.bossPhase2 && std::max(s.score[0],s.score[1])>=cfg.bossThreshold) {
        s.bossPhase2=true; notices.push_back({EventKind::BossPhase,Side::Far});
    }
    setServe(s.pointWinner);
}
void Match::tick(const std::array<Intent,2>& inputs) {
    notices.clear();
    double dt=1/cfg.hz;
    s.phaseTime+=dt;
    if (s.phase==Phase::Point) {
        for (auto& a:s.players) { a.stamina=meter(a.stamina+cfg.staminaRegen*dt); a.balance=meter(a.balance+cfg.balanceRegen*dt); }
        if (s.phaseTime>=cfg.pointDelay) nextPoint();
        return;
    }
    if (s.phase==Phase::Serve) {
        if (inputs[index(s.server)].action!=Action::Swing) return;
        Vec aim=serviceTarget();
        auto& p=cfg.shots[index(Shot::Clear)];
        auto v=launchVelocity(cfg,s.ball.pos,aim,cfg.serveAngle,p.minSpeed,p.maxSpeed);
        send(s.server,v,Shot::Clear,EventKind::Serve,true);
        return;
    }
    if (s.phase!=Phase::Rally) return;
    const Side receiver=other(s.last);
    const bool canStartSwing=canSwing(receiver);
    for (Side side:{Side::Near,Side::Far}) move(side,inputs[index(side)],dt);
    swing(receiver,inputs[index(receiver)],dt,canStartSwing);
    // The last dash movement still extends reach for this step's swing.
    for (auto& a:s.players) a.dashLeft=remaining(a.dashLeft,dt);
    auto collision=advance(cfg,s.ball,dt);
    s.flightTime=(flightSteps+collision.fraction)/cfg.hz;
    ++flightSteps;
    if (const auto& tape=collision.tape) notices.push_back({EventKind::Tape,s.last,Shot::Clear,tape->pos,tape->vel});
    if (collision.kind==Contact::Ground || collision.kind==Contact::Net) {
        scorePoint(judge(cfg,s,collision.kind,s.ball.pos),collision.kind);
    } else if (flightSteps>=flightStepLimit(cfg)) {
        scorePoint({other(s.last),Fault::Out},Contact::None);
    }
}
}
