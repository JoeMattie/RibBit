#include "HitsForTheEye.h"

#include "pedals/SwingForTheEye.h"

namespace iconsequence::mixer {

namespace {
constexpr float quietestHit = -36, softerIsNone = 12; // In decibels.
constexpr float usualFallsBy = 6;                     // Decibels in a second, so that softer hits count after a while.

double secondsBetween(LiveEngine::Clock::time_point from, LiveEngine::Clock::time_point to)
{
    return std::chrono::duration<double>(to - from).count();
}

// How much of a hit can still be seen after so long. With one hit after the other, the picture goes down as far as
// swingFor() allows for that many in a second.
float staysAfter(double seconds)
{
    return seconds > 0 ? static_cast<float>(1 - swingFor(1 / seconds)) : 1.0f;
}
} // namespace

void HitsForTheEye::follow(const LoudnessIntoPlaces& loudness, Clock::time_point now)
{
    const auto fallen = usualFallsBy * static_cast<float>(secondsBetween(lastLook.value_or(now), now));
    lastLook = now;
    Look look{now, {}};
    for (size_t place = 0; place < loudness.size(); ++place) {
        const auto decibels = juce::Decibels::gainToDecibels(loudness[place]);
        usual[place] = std::max({decibels, usual[place] - fallen, quietestHit});
        look.hits[place] = juce::jlimit(0.0f, 1.0f, 1 - (usual[place] - decibels) / softerIsNone);
    }
    looks.push_back(look);
    while (staysAfter(secondsBetween(looks.front().at, now)) <= 0)
        looks.pop_front();

    shown = {};
    for (const auto& each : looks) {
        const auto stays = staysAfter(secondsBetween(each.at, now));
        for (size_t place = 0; place < shown.size(); ++place)
            shown[place] = std::max(shown[place], stays * each.hits[place]);
    }
}

void HitsForTheEye::forget()
{
    looks.clear();
    lastLook.reset();
    usual.fill(quietestHit);
    shown = {};
}

} // namespace iconsequence::mixer
