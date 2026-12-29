#include "synth/mix/Loudness.h"

#include <cmath>
#include <limits>

namespace iconsequence {

namespace {

constexpr float loudestSound = 1e12f; // No sound gets there, also not through several compressors with all their Gain.
constexpr float silence = -std::numeric_limits<float>::infinity();

} // namespace

Loudness::Loudness(double sampleRateToUse, float zero)
    : sampleRate(sampleRateToUse), zeroDecibels(zero), peak(sampleRateToUse), inDecibels(silence)
{
}

void Loudness::add(float level)
{
    const float now = peak.next(level < loudestSound ? level : 0.0f);
    if (now == loudest) // It stays the same for many samples.
        return;
    loudest = now;
    inDecibels = 20 * std::log10(loudest / zeroDecibels);
}

void Loudness::turnDown(float gain)
{
    if (gain > 0) // Else only the sound of another song still comes, and any sound is endlessly far above a level of 0.
        zeroDecibels *= gain;
    peak.turnDown(gain);
    loudest = 0; // The next sample works it out again.
    inDecibels = silence;
}

void Loudness::forget()
{
    peak = RecentPeak(sampleRate);
    loudest = 0;
    inDecibels = silence;
}

} // namespace iconsequence
