#include "core/playback/PlayOrder.h"

#include <algorithm>
#include <cstdlib>

namespace iconsequence {

namespace {

int lastPlaceOf(const Song& song)
{
    return static_cast<int>(song.order.size()) - 1;
}

/// The place that was asked for, or when the order has changed, the nearest one that plays the same pattern.
std::optional<int> placeOf(const Song& song, const PlayPosition& position)
{
    if (!position.orderIndex)
        return std::nullopt;
    std::optional<int> nearest;
    for (int index = 0; index <= lastPlaceOf(song); ++index) {
        if (song.order[index] != position.pattern)
            continue;
        if (!nearest || std::abs(index - *position.orderIndex) < std::abs(*nearest - *position.orderIndex))
            nearest = index;
    }
    return nearest;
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
    return {song.order.at(0), 0, 0};
}

bool canPlay(const Song& song, const PlayPosition& position)
{
    const Pattern* pattern = song.findPattern(position.pattern);
    return pattern && position.step >= 0 && position.step < playedStepCount(*pattern);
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
        const PlayPosition position{song.order[index], index, 0};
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

std::optional<PlayPosition> firstPlayable(const Song& song, const PlayPosition& wanted, const PlayOptions& options)
{
    if (!wanted.orderIndex) {
        for (const int step : {wanted.step, 0})
            if (const PlayPosition position{wanted.pattern, std::nullopt, step}; canPlay(song, position))
                return position;
        return std::nullopt;
    }
    const auto place = placeOf(song, wanted);
    if (!place)
        return nextPlayable(song, *wanted.orderIndex, options);
    const PlayPosition position{wanted.pattern, *place, wanted.step};
    if (contains(playingOrder(song, *place, options), *place) && canPlay(song, position))
        return position;
    return nextPlayable(song, *place, options);
}

PlayPosition choosePlayStart(PlayFrom from, const PlayPosition& shown, const std::optional<PlayPosition>& stoppedAt)
{
    const bool samePlace =
        stoppedAt && stoppedAt->pattern == shown.pattern && stoppedAt->orderIndex == shown.orderIndex;
    return from == PlayFrom::whereItStopped && samePlace ? *stoppedAt : shown;
}

} // namespace iconsequence
