#include "HitsForTheEye.h"

namespace iconsequence::mixer {

namespace {
using namespace std::chrono_literals;
using Seconds = std::chrono::duration<double>;

constexpr float quietestHit = -36, softerIsNone = 12; // In decibels.
constexpr float usualFallsBy = 6;                     // Decibels in a second, so that softer hits count after a while.
constexpr float jumpOfHit = 0.25f, goesOnFrom = 0.5f; // As shares of what opens the flaps wide.
constexpr auto staysOpen = 100ms, shutsWithin = 200ms, fastHitsAreWithin = 333ms;
} // namespace

void HitsForTheEye::follow(const LoudnessIntoPlaces& loudness, Clock::time_point now)
{
    const auto fallen = usualFallsBy * static_cast<float>(Seconds{now - lastLook.value_or(now)}.count());
    lastLook = now;
    for (size_t place = 0; place < loudness.size(); ++place) {
        auto& flap = flaps[place];
        const auto decibels = juce::Decibels::gainToDecibels(loudness[place]);
        flap.usual = std::max({decibels, flap.usual - fallen, quietestHit});
        flap.follow(juce::jlimit(0.0f, 1.0f, 1 - (flap.usual - decibels) / softerIsNone), now);
        shown[place] = flap.widthAt(now);
    }
}

void HitsForTheEye::forget()
{
    flaps.fill({.usual = quietestHit});
    lastLook.reset();
    shown = {};
}

void HitsForTheEye::Flap::follow(float share, Clock::time_point now)
{
    const bool goesOn = share >= goesOnFrom;
    const bool isHit = share - before >= jumpOfHit || (goesOn && before < goesOnFrom);
    before = share;
    if (!isHit && !goesOn)
        return;
    width = std::max(widthAt(now), share);
    openUntil = std::max(openUntil, now);
    if (!isHit || (lastHit && now - *lastHit <= staysOpen)) // One hit can get louder for a moment.
        return;
    const bool isFast = lastHit && now - *lastHit < fastHitsAreWithin;
    openUntil = now + (isFast ? fastHitsAreWithin : staysOpen);
    lastHit = now;
}

float HitsForTheEye::Flap::widthAt(Clock::time_point time) const
{
    const double shut = Seconds{time - openUntil} / Seconds{shutsWithin};
    return width * static_cast<float>(juce::jlimit(0.0, 1.0, 1 - shut));
}

} // namespace iconsequence::mixer
