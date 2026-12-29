#include "synth/mix/FilterFollower.h"

#include "core/model/TrackFilter.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr float mostOctaves = 5;
constexpr float quietest = -40;      // In decibels. It stays closed below that.
constexpr float loudest = -6;        // It opens no further above that.
constexpr double moveSeconds = 0.02; // As for a fader.

// The start of a note is bright, and the way there is no jump that clicks. Between two short notes of a fast bass, it
// closes by about a third, so that each of them opens it again.
constexpr double openSeconds = 0.005;
constexpr double closeSeconds = 0.15;
constexpr float nothing = 1e-4f; // Of `opening`. That is much less than anybody can hear.

float shareOfFrame(double seconds, double sampleRate)
{
    return static_cast<float>(1 - std::exp(-1 / (seconds * sampleRate)));
}

} // namespace

FilterFollower::FilterFollower(double sampleRateToUse, float zeroDecibels)
    : moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
    , openStep(shareOfFrame(openSeconds, sampleRateToUse))
    , closeStep(shareOfFrame(closeSeconds, sampleRateToUse))
    , loudness(sampleRateToUse, zeroDecibels)
{
}

void FilterFollower::follow(HeardValue wanted)
{
    if (!isUsed()) // It has not listened, so what it knows is old.
        rest();
    const HeardValue percent = withinRange<Follow>(wanted);
    amount.follow({mostOctaves * percent.now / 100, percent.slides}, moveFrames);
}

void FilterFollower::arrive()
{
    amount.arrive();
    rest();
}

void FilterFollower::rest()
{
    if (isAtRest())
        return;
    loudness.forget();
    opening = 0;
}

float FilterFollower::next(float level)
{
    loudness.add(level);
    const float aim = std::clamp((loudness.decibels() - quietest) / (loudest - quietest), 0.0f, 1.0f);
    opening += (aim > opening ? openStep : closeStep) * (aim - opening);
    if (loudness.isNothing() && opening < nothing) // From here on it is like a new one.
        opening = 0;
    return amount.next() * opening;
}

} // namespace iconsequence
