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
    for (size_t group = 0; group < places.groups.size(); ++group)
        places.groups[group] = std::max(places.groups[group], others.groups[group]);
    places.master = std::max(places.master, others.master);
    return places;
}

MeterPlaces fallen(MeterPlaces places, double seconds)
{
    const auto left = static_cast<float>(std::pow(10.0, -decibelsPerSecond * seconds / 20));
    for (float& place : places.tracks)
        place *= left;
    for (float& place : places.groups)
        place *= left;
    places.master *= left;
    return places;
}

// Also for a new sound: a long tail goes on in the engine after nobody hears it any more.
MeterPlaces withoutWhatIsTooSoft(MeterPlaces places)
{
    const auto isTooSoft = [](float place) { return place < leastToHear; };
    std::replace_if(places.tracks.begin(), places.tracks.end(), isTooSoft, 0.0f);
    std::replace_if(places.groups.begin(), places.groups.end(), isTooSoft, 0.0f);
    places.master = isTooSoft(places.master) ? 0.0f : places.master;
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
    places = withoutWhatIsTooSoft(places);
    return std::exchange(shown, places) != places;
}

} // namespace iconsequence::mixer
