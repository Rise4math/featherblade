#pragma once
#include "Rules.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace feather {
struct Vec {
    double x{}, y{}, z{};
    Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec operator*(double k) const { return {x*k,y*k,z*k}; }
    double size() const { return std::sqrt(x*x+y*y+z*z); }
    double flatSize() const { return std::hypot(x,y); }
    Vec flat() const { return {x,y,0}; }
    Vec unit() const { auto n=size(); return n>1e-9 ? *this*(1/n) : Vec{}; }
};
inline double bounded(double x,double lo,double hi) { return std::clamp(x,lo,hi); }
struct Ball { Vec pos{}, vel{}; bool ignoringTape{}; };
enum class Contact { None, Tape, Ground, Net };
struct Impact {
    Contact kind{Contact::None};
    double fraction{1};
    std::optional<Ball> tape{};
};
struct Sample { double time; Vec pos, vel; };
struct Forecast {
    std::vector<Sample> samples;
    Contact end{Contact::None};
    Vec landing{};
    double duration{}, apex{}, netZ{};
    bool clippedTape{};
};
double netHeight(const Rules& r,double y);
bool inCourt(const Rules& r,Vec p);
int flightStepLimit(const Rules& r);
Impact advance(const Rules& r,Ball& ball,double dt);
Forecast predict(const Rules& r,Ball start);
Vec launchVelocity(const Rules& r,Vec from,Vec aim,double angle,double minSpeed,double maxSpeed);
Vec attackVelocity(const Rules& r,Vec from,Vec aim,double topAngle,double speed);
}
