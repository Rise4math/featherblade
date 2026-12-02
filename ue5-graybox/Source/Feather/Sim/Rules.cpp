#include "Rules.h"
#include "Match.h"
#include <algorithm>
#include <cmath>
#include <locale>
#include <sstream>
#include <unordered_set>

namespace feather {
namespace {
struct Field { const char* key; double Rules::*member; };
constexpr Field fields[] = {
#define FEATHER_RULE(key) {#key, &Rules::key},
#include "RuleFields.inl"
#undef FEATHER_RULE
};
constexpr const char* shotKeys[] = {"Clear","Smash","Drop","Drive","Net"};
std::string trim(std::string s) {
    auto first = s.find_first_not_of(" \t\r\n");
    return first == std::string::npos ? "" : s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
}
bool number(const std::string& s, double& value) {
    std::istringstream input(s);
    input.imbue(std::locale::classic());
    return (input >> value) && input.eof() && std::isfinite(value);
}
}
bool readRules(std::string_view text, Rules& out, std::string& error) {
    Rules parsed{};
    std::unordered_set<std::string> seen;
    std::istringstream lines{std::string(text)};
    std::string line;
    while (std::getline(lines,line)) {
        line = trim(line.substr(0,line.find('#')));
        if (line.empty() || line.front() == '[') continue;
        auto split = line.find('=');
        if (split == std::string::npos) { error = "Expected key=value: " + line; return false; }
        auto key = trim(line.substr(0,split));
        auto value = trim(line.substr(split+1));
        if (!seen.insert(key).second) { error = "Duplicate rule: " + key; return false; }
        bool found = false;
        for (const auto& f : fields) {
            if (key != f.key) continue;
            found = true;
            if (!number(value,parsed.*(f.member)) || parsed.*(f.member) < 0) {
                error = "Invalid non-negative number: " + key; return false;
            }
            break;
        }
        for (int i=0;i<5 && !found;++i) {
            if (key != shotKeys[i]) continue;
            found = true;
            std::replace(value.begin(),value.end(),',',' ');
            std::istringstream parts(value);
            parts.imbue(std::locale::classic());
            auto& p = parsed.shots[i];
            std::string extra;
            if (!(parts >> p.angle >> p.minSpeed >> p.maxSpeed >> p.targetDepth >> p.pressure) ||
                (parts >> extra) || !(p.angle > -75 && p.angle < 85 && p.minSpeed > 0 &&
                p.maxSpeed >= p.minSpeed && p.maxSpeed < 160 && p.targetDepth > 0 && p.pressure >= 0)) {
                error = "Invalid shot: " + key; return false;
            }
        }
        if (!found) { error = "Unknown rule: " + key; return false; }
    }
    for (const auto& f : fields) if (!seen.count(f.key)) { error = std::string("Missing rule: ") + f.key; return false; }
    for (auto key : shotKeys) if (!seen.count(key)) { error = std::string("Missing shot: ") + key; return false; }
    if (!(parsed.hz >= 60 && parsed.hz <= 480 && parsed.gravity >= 3 && parsed.gravity <= 25 && parsed.drag < 1 &&
        parsed.radius > 0 && parsed.radius < parsed.serveHeight && parsed.serviceLine < parsed.serveDepth &&
        parsed.serveDepth < parsed.halfLength && parsed.halfWidth > 0 && parsed.netWidth >= parsed.halfWidth &&
        parsed.netCentre <= parsed.netPost && parsed.netCentre > parsed.serveHeight &&
        parsed.netClearance + parsed.racketLead < parsed.halfLength && parsed.tapeSpeedKeep <= 1 &&
        parsed.reach > 0 && parsed.reachLow < parsed.sweetHeight && parsed.sweetHeight < parsed.reachHigh &&
        parsed.runSpeed > 0 && parsed.acceleration > 0 && parsed.counterWindow > 0 &&
        parsed.counterWindow < parsed.normalWindow && parsed.swingRecovery > parsed.swingBuffer &&
        parsed.counterReach > 0 && parsed.counterReach <= 1 && parsed.counterBalance <= 100 &&
        parsed.rescueQuality <= 1 && parsed.rescueStretch <= 1 &&
        parsed.dashDuration > 0 && parsed.dashCooldown >= parsed.dashDuration &&
        parsed.fatigueSlow < 1 && parsed.imbalanceSlow < 1 && parsed.skillCost > 0 && parsed.skillCost <= 100 &&
        parsed.smashSpeed >= parsed.shots[index(Shot::Smash)].minSpeed &&
        parsed.smashSpeed <= parsed.shots[index(Shot::Smash)].maxSpeed &&
        parsed.skillSpeed > 1 && parsed.skillAngle <= 40 && parsed.skillDepth > 0 && parsed.skillDepth <= 1 &&
        parsed.skillPressure >= 1 && parsed.shots[index(Shot::Smash)].angle <= 0 &&
        parsed.shots[index(Shot::Smash)].angle - parsed.skillAngle >= -75 &&
        parsed.bossThreshold > 0 && parsed.bossThreshold < parsed.pointsToWin &&
        std::floor(parsed.pointsToWin) == parsed.pointsToWin && std::floor(parsed.bossThreshold) == parsed.bossThreshold &&
        parsed.easyFactor > 0 && parsed.hardFactor > 0 && parsed.maxFlight >= 3 && parsed.maxFlight <= 30)) {
        error = "Rules contain inconsistent court, timing, flight or match limits"; return false;
    }
    double topSpeed = parsed.smashSpeed*parsed.skillSpeed;
    for (const auto& p : parsed.shots) topSpeed = std::max(topSpeed,p.maxSpeed);
    if (!(topSpeed <= 160 && parsed.drag*topSpeed/parsed.hz <= 0.7)) {
        error = "Raise integration rate or lower launch speed and drag"; return false;
    }
    if (parsed.windSpeed<=0) {
        error = "windSpeed must be positive. Use 1 to keep the base running speed.";
        return false;
    }
    Match opening(parsed,1);
    Intent serve;
    serve.action=Action::Swing;
    opening.tick({serve,Intent{}});
    const auto& flight=opening.forecast();
    if (flight.end!=Contact::Ground || judge(parsed,opening.state(),flight.end,flight.landing).reason!=Fault::Inside) {
        error = "Configured serve cannot land in the diagonal service box. Check serveAngle, serveHeight, serveDepth and Clear speeds.";
        return false;
    }
    out = parsed; error.clear(); return true;
}
}
