#include "HitsForTheEye.h"

namespace iconsequence::mixer {

namespace {
using namespace std::chrono_literals;
using Seconds = std::chrono::duration<double>;

constexpr float jumpOfHit = 0.25f, goesOnFrom = 0.5f; // As shares of what opens the flaps wide.
constexpr auto staysOpen = 100ms, shutsWithin = 200ms, fastHitsAreWithin = 333ms;
constexpr float inaudible = 0.001f; // 60 dB below full scale.
constexpr auto longestPause = 1s;
} // namespace

void HitsForTheEye::follow(const LoudnessIntoPlaces& loudness, Clock::time_point now)
{
    const auto sinceLast = Seconds{now - lastLook.value_or(now)}.count();
    lastLook = now;
    for (size_t place = 0; place < loudness.size(); ++place) {
        auto& flap = flaps[place];
        if (loudness[place] > inaudible)
            flap.lastSound = now;
        flap.usual.hear(loudness[place], sinceLast);
        flap.follow(flap.usual.shareOf(loudness[place]), now);
        shown[place] = flap.widthAt(now);
    }
}

void HitsForTheEye::forget()
{
    flaps = {};
    lastLook.reset();
    shown = {};
}

bool HitsForTheEye::isSounding(size_t place) const
{
    const auto& lastSound = flaps[place].lastSound;
    return lastSound && *lastLook - *lastSound < longestPause;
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
