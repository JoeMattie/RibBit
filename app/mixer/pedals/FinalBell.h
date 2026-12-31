#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

inline constexpr int finalBellWidth = 509;
inline const juce::Rectangle<int> bellRing{31, 35, 119, 60}, bellMarquee{22, 5, 464, 24};

class Fight {
public:
    using Clock = std::chrono::steady_clock;
    FightFrame follow(float level, Clock::time_point now);

private:
    Clock::time_point litUntil{};
    std::optional<Clock::time_point> lastHit;
    float previous = 0;
    int direction = -1;
    bool jumps = false;
};

std::shared_ptr<const PedalDesign> finalBell();

} // namespace iconsequence::mixer
