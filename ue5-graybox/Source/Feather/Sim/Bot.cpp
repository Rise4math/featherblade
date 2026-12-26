#include "Bot.h"
#include <limits>

namespace feather {
void Bot::plan(const Match& game,double uncertainty) {
    auto& s=game.state();
    auto& r=game.rules();
    const double spread=r.botAimError*uncertainty;
    // Keep recovering when a prediction is outside the lines by more than our aim error.
    const auto& landing=game.forecast().landing;
    if (std::abs(landing.y)>r.halfWidth+spread || std::abs(landing.x)>r.halfLength+spread) {
        fired=true;
        return;
    }
    auto& me=s.players[index(side)];
    auto& foe=s.players[index(other(side))];
    double dir=forward(side), now=s.flightTime;
    double best=std::numeric_limits<double>::max();
    bool phaseTwo=side==Side::Far && s.bossPhase2;
    Vec contact{};
    for (const auto& k:game.forecast().samples) {
        if (k.time<now || k.pos.x*dir>=0 || k.pos.z<r.reachLow || k.pos.z>r.reachHigh) continue;
        Vec feet=k.pos.flat()-Vec{dir*r.racketLead,0,0};
        double travel=(feet-me.pos).flatSize();
        double travelTime=std::max(0.,travel-game.reach(side)*0.45)/game.speed(side);
        double lateness=std::max(0.,now+travelTime+game.speed(side)/(2*r.acceleration)-k.time);
        double idealHeight=r.sweetHeight+(phaseTwo ? 0.38 : 0.12);
        double cost=12*lateness+std::abs(k.pos.z-idealHeight)*0.72+0.035*travel;
        if (cost<best) {
            best=cost; destination=feet; contact=k.pos; hitAt=k.time;
            hurry=lateness>0.045 || (travel>r.reach && travelTime>(k.time-now)*0.89);
        }
    }
    if (best==std::numeric_limits<double>::max()) { fired=true; return; }
    destination.y+=rng.signedUnit()*spread*0.55;
    hitAt+=rng.signedUnit()*r.botTimingError*uncertainty;
    bool high=contact.z>r.netCentre+0.36 && -contact.x*dir<r.halfLength*0.79;
    bool opening=std::abs(foe.pos.y)>r.halfWidth*0.42 || foe.balance<67;
    mode=(phaseTwo || (me.stamina>26 && (opening || high))) ? Tactic::Attack : Tactic::Rally;
    double roll=rng.unit();
    if (mode==Tactic::Attack && high && roll<(phaseTwo ? 0.80 : 0.52)) shot=Shot::Smash;
    else if (contact.z>r.netCentre+0.14 && mode==Tactic::Attack && roll<0.83) shot=Shot::Drive;
    else if (-contact.x*dir<r.serviceLine && contact.z>r.netCentre-0.4 && roll<0.60) shot=Shot::Net;
    else if (contact.z>r.netCentre+0.12 && std::abs(foe.pos.x)>r.halfLength*0.54 && roll<0.65) shot=Shot::Drop;
    else shot=Shot::Clear;
    double lane=foe.pos.y>0 ? -1 : 1;
    if (std::abs(foe.pos.y)<0.25) lane=rng.unit()<0.5 ? -1 : 1;
    aim=game.defaultAim(side,shot);
    aim.y=lane*r.halfWidth*(mode==Tactic::Attack ? 0.85 : 0.67)+rng.signedUnit()*spread;
    aim.x+=rng.signedUnit()*spread;
    action=Action::Swing;
    if (shot==Shot::Smash && me.ap>=r.skillCost && roll<0.38) action=Action::Skill;
    else if (mode==Tactic::Attack && roll>0.80) action=Action::Counter;
}
Intent Bot::think(const Match& game,Difficulty difficulty) {
    Intent input{};
    auto& s=game.state();
    auto& r=game.rules();
    auto& me=s.players[index(side)];
    if (s.phase==Phase::Serve) {
        if (s.server==side && s.phaseTime>=r.serveWait) input.action=Action::Swing;
        return input;
    }
    if (s.phase!=Phase::Rally) return input;
    double factor=difficulty==Difficulty::Easy ? r.easyFactor : difficulty==Difficulty::Hard ? r.hardFactor : 1;
    if (s.flightId!=seen) {
        seen=s.flightId; planned=false; fired=false; dashed=false; hurry=false;
        reactAt=r.reaction*factor*(0.80+0.40*rng.unit());
        destination={-forward(side)*r.halfLength*0.50,0,0};
    }
    if (s.last!=side && s.flightTime>=reactAt && !planned) { plan(game,factor); planned=true; }
    Vec distance=destination-me.pos;
    input.move=distance.flat().unit()*bounded(distance.flatSize()/0.28,0,1);
    if (s.last!=side && planned && !fired) {
        if (hurry && !dashed && game.canDash(side) && me.stamina>=r.dashCost+r.swingCost &&
            distance.flatSize()>r.reach*0.75 &&
            hitAt-s.flightTime<=r.dashDuration+distance.flatSize()/game.speed(side)*0.5) {
            input.dash=true; dashed=true;
        }
        if (s.flightTime>=hitAt && game.canSwing(side)) {
            input.action=action; input.shot=shot; input.aim=aim; fired=true;
        }
    }
    return input;
}
}
