#include "core/playback/PlayOrder.h"

#include <algorithm>
#include <cstddef>

namespace iconsequence {

namespace {

int lastPlaceOf(const Song& song)
{
    return static_cast<int>(song.order.size()) - 1;
}

/// The places that can come up. `place` is the one that repeats when no group does.
PlaceRange playingOrder(const Song& song, int place, const PlayOptions& options)
{
    const int last = lastPlaceOf(song);
    if (!options.loopPattern)
        return {0, last};
    if (!options.group)
        return place >= 0 && place <= last ? PlaceRange{place, place} : PlaceRange{0, 0};
    const int first = std::clamp(options.group->first, 0, last);
    return {first, std::clamp(options.group->last, first, last)};
}

bool contains(const PlaceRange& range, int place)
{
    return place >= range.first && place <= range.last;
}

} // namespace

PlayPosition startOfSong(const Song& song)
{
    return {song.order.empty() ? std::nullopt : std::optional(0), 0};
}

bool canPlay(const Song& song, const PlayPosition& position)
{
    const auto place = position.place;
    return place && contains({0, lastPlaceOf(song)}, *place) && position.step >= 0
        && position.step < playedStepCount(song, song.order[static_cast<std::size_t>(*place)]);
}

std::optional<PlayPosition> nextPlayable(const Song& song, int place, const PlayOptions& options)
{
    if (song.order.empty())
        return std::nullopt;
    const auto [first, last] = playingOrder(song, place, options);
    const bool endsAfterLast = !options.loopPattern && !options.repeatSong;
    if (endsAfterLast && place > last)
        return std::nullopt;

    const int start = contains({first, last}, place) ? place : first;
    const int count = last - first + 1;
    for (int looked = 0; looked < count; ++looked) {
        const int index = first + (start - first + looked) % count;
        if (endsAfterLast && index < start)
            return std::nullopt;
        const PlayPosition position{index, 0};
        if (canPlay(song, position))
            return position;
    }
    return std::nullopt;
}

std::optional<PlayPosition> nextPlayableAfter(const Song& song, int place, const PlayOptions& options)
{
    const bool repeatsPlace = options.loopPattern && !options.group;
    return nextPlayable(song, repeatsPlace ? place : place + 1, options);
}

std::optional<PlayPosition> nextStep(const Song& song, const PlayPosition& position, const PlayOptions& options)
{
    const PlayPosition next{position.place, position.step + 1};
    return canPlay(song, next) ? next : nextPlayableAfter(song, position.place.value(), options);
}

std::optional<PlayPosition> firstPlayable(const Song& song, const PlayPosition& wanted, const PlayOptions& options)
{
    const auto place = wanted.place;
    if (!place)
        return std::nullopt;
    if (contains(playingOrder(song, *place, options), *place))
        for (const int step : {wanted.step, 0})
            if (const PlayPosition position{place, step}; canPlay(song, position))
                return position;
    return nextPlayable(song, *place, options);
}

PlayPosition choosePlayStart(PlayFrom from, const PlayPosition& shown, const std::optional<PlayPosition>& stoppedAt)
{
    const bool samePlace = stoppedAt && stoppedAt->place == shown.place;
    return from == PlayFrom::whereItStopped && samePlace ? *stoppedAt : shown;
}

} // namespace iconsequence
