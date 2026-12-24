#pragma once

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

/// A choice that changes without a click: the old one fades out, then the new one fades in.
template <typename Choice>
class FadedChoice {
public:
    void jumpTo(Choice choice)
    {
        playing = choice;
        share = 1;
    }

    /// Moves on by this part of a fade. True when the new choice comes in, which is still silent then.
    bool follow(Choice wanted, double step)
    {
        const bool changes = playing != wanted && share == 0;
        if (changes)
            playing = wanted;
        share = std::clamp(share + (playing == wanted ? step : -step), 0.0, 1.0);
        return changes;
    }

    Choice now() const { return playing; }
    double loudness() const { return share; }

private:
    Choice playing{};
    double share = 1;
};

} // namespace iconsequence
