#pragma once
#include <array>
#include <string>
#include <string_view>

namespace feather {

enum class Shot { Clear, Smash, Drop, Drive, Net };
enum class Side { Near, Far };
constexpr int index(Side s) { return static_cast<int>(s); }
constexpr int index(Shot s) { return static_cast<int>(s); }
constexpr Side other(Side s) { return s == Side::Near ? Side::Far : Side::Near; }
constexpr double forward(Side s) { return s == Side::Near ? 1.0 : -1.0; }

struct Profile {
    double angle, minSpeed, maxSpeed, targetDepth, pressure;
};

struct Rules {
#define FEATHER_RULE(key) double key{};
#include "RuleFields.inl"
#undef FEATHER_RULE
    std::array<Profile, 5> shots{};
};

// Both the game and the native tests parse the same staged file. Units are metres and seconds.
bool readRules(std::string_view text, Rules& out, std::string& error);
}
