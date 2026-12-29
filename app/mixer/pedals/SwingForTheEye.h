#pragma once

#include "../../app.h"

#include <algorithm>

namespace iconsequence::mixer {

// How far a picture may go up and down when it does so this many times in a second, from 0 for not at all to 1. Up to
// 2 times it goes all the way. Then it goes less and less, and from 3 times on it stays up, because faster flashing is
// bad for the eyes, and for some people dangerous.
inline double swingFor(double timesPerSecond)
{
    constexpr double fullUpTo = 2, noneFrom = 3;
    return std::clamp((noneFrom - timesPerSecond) / (noneFrom - fullUpTo), 0.0, 1.0);
}

// How much of a hit can still be seen after so long. With one hit after the other, the picture goes down as far as
// swingFor() allows for that many in a second.
inline float staysAfter(double seconds)
{
    return seconds > 0 ? static_cast<float>(1 - swingFor(1 / seconds)) : 1.0f;
}

// Whatever is softer counts as silence. It is 60 dB below full scale.
inline constexpr float inaudible = 0.001f;

// How loud the hits of a sound are at the moment, so that those of a quiet one can be seen as well. It goes by the
// loudest of the last seconds.
class UsualLoudness {
public:
    // Call this for each picture, so long after the one before.
    void hear(float loudness, double seconds)
    {
        constexpr float fallsBy = 6; // Decibels in a second, so that softer hits count after a while.
        usual = std::max({decibelsOf(loudness), usual - fallsBy * static_cast<float>(seconds), quietest});
    }
    // How much of a hit this is, from 0 for none to 1.
    float shareOf(float loudness) const
    {
        constexpr float softerIsNone = 12;
        return std::clamp(1 - (usual - decibelsOf(loudness)) / softerIsNone, 0.0f, 1.0f);
    }

private:
    static float decibelsOf(float loudness) { return juce::Decibels::gainToDecibels(loudness); }

    static constexpr float quietest = -36;
    float usual = quietest;
};

} // namespace iconsequence::mixer
