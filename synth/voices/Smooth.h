#pragma once

#include "synth/voices/Ramp.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

/// The share of the way that a value goes during this many samples, when it moves fast at first and ever
/// slower, with this time constant.
inline double shareOfWay(double frames, double seconds, double sampleRate)
{
    return 1 - std::exp(-frames / (seconds * sampleRate));
}

/// Goes this share of the way, and arrives when nothing audible is left of it.
inline double moved(double from, double to, double share)
{
    constexpr double nothing = 1e-9;
    const double next = from + share * (to - from);
    return std::abs(to - next) < nothing ? to : next;
}

/// Goes this far in a straight line, but not past the end.
inline double stepped(double from, double to, double step)
{
    constexpr double roundingError = 1e-9; // Left over, it would cost another sample.
    const double next = std::clamp(to, from - step, from + step);
    return std::abs(to - next) < roundingError ? to : next;
}

/// How long the next tick may be for something that has this far to go in a straight line, so that it ends
/// on the right sample. When that is between two samples, there is a tick of one sample there.
inline int framesUntilEnd(double distance, double perFrame)
{
    constexpr double roundingError = 1e-6;
    if (distance <= 0)
        return longestTick;
    return static_cast<int>(
        std::clamp(std::floor(distance / perFrame + roundingError), 1.0, static_cast<double>(longestTick)));
}

/// A choice that changes without a click: the old one fades out, then the new one fades in.
template <typename Choice>
class FadedChoice {
public:
    void jumpTo(Choice choice)
    {
        playing = choice;
        share = 1;
    }

    /// Moves on by this part of a fade. True when the new choice has come in, from silence.
    bool follow(Choice wanted, double step)
    {
        const bool comesIn = share == 0 && playing != wanted;
        if (comesIn)
            playing = wanted;
        share = stepped(share, playing == wanted ? 1 : 0, step);
        return comesIn;
    }

    /// The next tick must not go past the moment between the two.
    int framesUntilTurn(Choice wanted, double perFrame) const
    {
        const bool isLeaving = share > 0 && playing != wanted;
        return framesUntilEnd(isLeaving ? share : 1 - share, perFrame);
    }

    Choice now() const { return playing; }
    double loudness() const { return share; }

private:
    Choice playing{};
    double share = 1;
};

} // namespace iconsequence
