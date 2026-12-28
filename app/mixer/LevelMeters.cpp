#include "LevelMeters.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr double decibelsPerSecond = 40; // On a fader, that is down to half the height in 0.3 seconds.
constexpr float leastToHear = 0.001f;    // 60 dB below the full level. Whatever is softer counts as silence.

MeterPlaces higherOf(MeterPlaces places, const MeterPlaces& others)
{
    for (size_t track = 0; track < places.tracks.size(); ++track)
        places.tracks[track] = std::max(places.tracks[track], others.tracks[track]);
    places.master = std::max(places.master, others.master);
    return places;
}

MeterPlaces fallen(MeterPlaces places, double seconds)
{
    const auto left = static_cast<float>(std::pow(10.0, -decibelsPerSecond * seconds / 20));
    const auto fall = [left](float& place) { place = place * left < leastToHear ? 0.0f : place * left; };
    std::for_each(places.tracks.begin(), places.tracks.end(), fall);
    fall(places.master);
    return places;
}
} // namespace

bool LevelMeters::update(const Levels& workedOut, Clock::time_point now, double delaySeconds)
{
    const auto before = std::exchange(lastUpdate, now);
    if (!before)
        return false; // Nobody has asked for the levels for a while, so these can be from long ago.

    waiting.add(metersOf(workedOut), now, delaySeconds);
    auto places = fallen(shown, std::chrono::duration<double>(now - *before).count());
    while (const auto next = waiting.next(now))
        places = higherOf(places, *next);
    return std::exchange(shown, places) != places;
}

} // namespace iconsequence::mixer
