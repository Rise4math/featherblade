#include "Flight.h"
#include <limits>

namespace feather {
namespace {
constexpr double degrees = 0.017453292519943295;
Vec acceleration(const Rules& r,Vec velocity) {
    Vec a=velocity*(-r.drag*velocity.size()); a.z-=r.gravity; return a;
}
Ball freeStep(const Rules& r,const Ball& b,double dt) {
    Vec middle=b.vel+acceleration(r,b.vel)*(dt*0.5);
    return {b.pos+middle*dt,b.vel+acceleration(r,middle)*dt,b.ignoringTape};
}
// Clip the swept centre against both halves of the finite, sloping net.
bool clip(double start,double end,double& lo,double& hi) {
    if (start<=0 && end<=0) return true;
    if (start>0 && end>0) return false;
    double t=start/(start-end);
    if (start>0) lo=std::max(lo,t); else hi=std::min(hi,t);
    return lo<=hi;
}
double netFraction(const Rules& r,Vec a,Vec b,double heightOffset) {
    double thickness=r.radius+r.netThickness*0.5;
    if (std::min(a.x,b.x)>thickness || std::max(a.x,b.x)<-thickness) return 2;
    double best=2, slope=(r.netPost-r.netCentre)/r.netWidth;
    for (double sign : {-1.,1.}) {
        double lo=0,hi=1;
        if (clip(a.x-thickness,b.x-thickness,lo,hi) && clip(-a.x-thickness,-b.x-thickness,lo,hi) &&
            clip(-sign*a.y,-sign*b.y,lo,hi) &&
            clip(sign*a.y-r.netWidth-r.radius,sign*b.y-r.netWidth-r.radius,lo,hi) &&
            clip(a.z-r.netCentre-slope*sign*a.y-heightOffset,b.z-r.netCentre-slope*sign*b.y-heightOffset,lo,hi))
            best=std::min(best,lo);
    }
    return best;
}
double groundFraction(const Rules& r,Vec a,Vec b) {
    if (a.z<=r.radius) return 0;
    return b.z<=r.radius ? (a.z-r.radius)/(a.z-b.z) : 2;
}
double unimpededRange(const Rules& r,double height,double speed,double angle) {
    Ball b{{0,0,height},{speed*std::cos(angle),0,speed*std::sin(angle)}};
    double dt=1/r.hz;
    const int limit=flightStepLimit(r);
    for (int i=0;i<limit;++i) {
        auto next=freeStep(r,b,dt);
        auto t=groundFraction(r,b.pos,next.pos);
        if (t<=1) return b.pos.x+(next.pos.x-b.pos.x)*t;
        b=next;
    }
    return b.pos.x;
}
Vec components(Vec direction,double angle,double speed) {
    Vec v=direction*(std::cos(angle)*speed);
    v.z=std::sin(angle)*speed;
    return v;
}
}
double netHeight(const Rules& r,double y) {
    return r.netCentre+(r.netPost-r.netCentre)*std::min(1.,std::abs(y)/r.netWidth);
}
bool inCourt(const Rules& r,Vec p) {
    return std::abs(p.x)<=r.halfLength+1e-9 && std::abs(p.y)<=r.halfWidth+1e-9;
}
int flightStepLimit(const Rules& r) {
    return static_cast<int>(std::ceil(r.maxFlight*r.hz));
}
Impact advance(const Rules& r,Ball& b,double dt) {
    if (b.ignoringTape && std::abs(b.pos.x)>r.radius+r.netThickness*0.5+1e-7) b.ignoringTape=false;
    Ball next=freeStep(r,b,dt);
    double floor=groundFraction(r,b.pos,next.pos);
    // Suppress repeated tape strikes while overlapping the net, but keep sweeping
    // the solid area below the tape so a slow shuttle cannot drop through it.
    double net=netFraction(r,b.pos,next.pos,b.ignoringTape ? -r.tapeBand : r.radius);
    if (floor>1 && net>1) { b=next; return {}; }
    double t=std::min(floor,net);
    b.pos=b.pos+(next.pos-b.pos)*t;
    b.vel=b.vel+(next.vel-b.vel)*t;
    if (floor<=net) { b.pos.z=r.radius; b.vel={}; return {Contact::Ground,t}; }
    if (b.ignoringTape || b.pos.z<netHeight(r,b.pos.y)-r.tapeBand || r.tapeSpeedKeep<=0) {
        b.vel={}; return {Contact::Net,t};
    }
    b.ignoringTape=true;
    b.vel=b.vel*r.tapeSpeedKeep;
    b.vel.z=std::max(0.,b.vel.z);
    const Ball tape=b;
    if (t<1) {
        auto after=advance(r,b,dt*(1-t));
        if (after.kind==Contact::Ground || after.kind==Contact::Net) return {after.kind,t+(1-t)*after.fraction,tape};
    }
    return {Contact::Tape,1,tape};
}
Forecast predict(const Rules& r,Ball b) {
    Forecast f;
    f.samples.reserve(static_cast<size_t>(3*r.hz));
    f.samples.push_back({0,b.pos,b.vel});
    f.apex=b.pos.z;
    double dt=1/r.hz;
    const int limit=flightStepLimit(r);
    for (int i=0;i<limit;++i) {
        Vec prior=b.pos;
        auto impact=advance(r,b,dt);
        if (impact.tape) f.clippedTape=true;
        f.duration=(i+impact.fraction)/r.hz;
        f.apex=std::max(f.apex,b.pos.z);
        if (prior.x*b.pos.x<=0 && prior.x!=b.pos.x)
            f.netZ=prior.z+(b.pos.z-prior.z)*(-prior.x/(b.pos.x-prior.x));
        f.samples.push_back({f.duration,b.pos,b.vel});
        if (impact.kind==Contact::Ground || impact.kind==Contact::Net) { f.end=impact.kind; break; }
    }
    f.landing=b.pos;
    return f;
}
Vec launchVelocity(const Rules& r,Vec from,Vec aim,double angle,double minSpeed,double maxSpeed) {
    Vec horizontal=(aim-from).flat();
    double distance=horizontal.flatSize(), radians=angle*degrees, low=minSpeed, high=maxSpeed;
    for (int i=0;i<16;++i) {
        double middle=(low+high)*0.5;
        if (unimpededRange(r,from.z,middle,radians)<distance) low=middle; else high=middle;
    }
    return components(horizontal.unit(),radians,(low+high)*0.5);
}
Vec attackVelocity(const Rules& r,Vec from,Vec aim,double topAngle,double speed) {
    Vec horizontal=(aim-from).flat();
    double distance=horizontal.flatSize();
    double low=-85*degrees, high=topAngle*degrees;
    // Seek the ground target by pitching a fast shot down. Net clearance is resolved in flight.
    for (int i=0;i<16;++i) {
        double middle=(low+high)*0.5;
        if (unimpededRange(r,from.z,speed,middle)<distance) low=middle; else high=middle;
    }
    return components(horizontal.unit(),(low+high)*0.5,speed);
}
}
