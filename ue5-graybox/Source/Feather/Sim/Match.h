#pragma once
#include "Flight.h"
#include <array>
#include <cstdint>

namespace feather {
enum class Action { None, Swing, Counter, Skill };
enum class Phase { Serve, Rally, Point, Blessing, Won, Lost };
enum class Blessing { None, Wind, Thunder, Mirror };
enum class Difficulty { Easy, Standard, Hard };
enum class Fault { Inside, Out, Net, WrongSide, ServiceBox };
enum class EventKind {
    Serve, Hit, Perfect, Rescue, DashRescue, Skill, Miss, NeedAP, Dash, Tape, Point, BossPhase, MatchEnd, Windup
};
struct Event {
    EventKind kind;
    Side side;
    Shot shot{Shot::Clear};
    Vec position{}, velocity{};
    Contact pointContact{Contact::None};
};
struct Intent {
    Vec move{}, aim{};
    Shot shot{Shot::Clear};
    Action action{Action::None};
    bool dash{};
};
struct Athlete {
    Vec pos{}, velocity{}, dashDir{};
    double stamina{100}, balance{100}, ap{};
    double dashLeft{}, dashLock{}, swingLock{}, bufferLeft{}, pressAt{};
    Action pending{Action::None};
    Shot queuedShot{Shot::Clear};
    Vec queuedAim{};
};
struct State {
    std::array<Athlete,2> players{};
    std::array<int,2> score{};
    Ball ball{};
    Phase phase{Phase::Serve};
    Side server{Side::Near}, last{Side::Near}, pointWinner{Side::Near};
    Blessing blessing{Blessing::None};
    Fault fault{Fault::Inside};
    bool boss{}, bossPhase2{}, serviceFlight{};
    double phaseTime{}, flightTime{}, serviceY{};
    unsigned flightId{}, strokes{};
};
class Random {
public:
    explicit Random(uint32_t seed=1) : state_(seed ? seed : 1) {}
    double unit() { state_^=state_<<13; state_^=state_>>17; state_^=state_<<5; return state_/4294967296.; }
    double signedUnit() { return unit()*2-1; }
private:
    uint32_t state_;
};
struct Decision { Side winner; Fault reason; };
Decision judge(const Rules& r,const State& state,Contact hit,Vec position);

class Match {
public:
    explicit Match(const Rules& r,uint32_t seed=1);
    const Rules& rules() const { return cfg; }
    const State& state() const { return s; }
    const Forecast& forecast() const { return path; }
    const std::vector<Event>& events() const { return notices; }
    void tick(const std::array<Intent,2>& intents);
    void restart(uint32_t seed);
    bool choose(Blessing choice);
    Vec defaultAim(Side side,Shot shot) const;
    Vec serviceTarget() const;
    double speed(Side side) const;
    bool canDash(Side side) const;
    bool canSwing(Side side) const;
    double reach(Side side) const;
    bool reachable(Side side,Vec position) const;
    double idealTime(Side side,double around) const;
    bool counterReady(Side side) const;
private:
    Rules cfg;
    State s{};
    Forecast path{};
    int flightSteps{};
    Random rng;
    std::vector<Event> notices;
    void setServe(Side server);
    bool perfectAt(Side side,double pressAt) const;
    void move(Side side,const Intent& input,double dt);
    void swing(Side side,const Intent& input,double dt,bool canStart);
    void send(Side side,Vec velocity,Shot shot,EventKind kind,bool service=false);
    void returnBall(Side side);
    void scorePoint(Decision d,Contact contact);
    void nextPoint();
};

// Carries fractional time and outstanding steps across render frames.
// Only the newest due step can use buttons sampled at the end of the frame.
class FixedClock {
    double accumulated{};
public:
    template<class F> void frame(double seconds,double hz,F&& step) {
        double dt=1/hz;
        accumulated+=std::max(0.,seconds);
        int budget=static_cast<int>(hz);
        while (budget-->0 && accumulated+1e-12>=dt) {
            accumulated-=dt;
            step(accumulated+1e-12<dt);
        }
    }
    void clear() { accumulated=0; }
};
}
