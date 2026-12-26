#pragma once
#include "Match.h"

namespace feather {
enum class Tactic { Rally, Attack };
class Bot {
public:
    explicit Bot(Side role,uint32_t seed=2) : side(role),rng(seed) {}
    Intent think(const Match& game,Difficulty difficulty=Difficulty::Standard);
    Tactic tactic() const { return mode; }
private:
    Side side;
    Random rng;
    unsigned seen{};
    bool planned{}, fired{}, hurry{}, dashed{};
    double reactAt{}, hitAt{};
    Vec destination{}, aim{};
    Shot shot{Shot::Clear};
    Action action{Action::Swing};
    Tactic mode{Tactic::Rally};
    void plan(const Match& game,double uncertainty);
};
}
