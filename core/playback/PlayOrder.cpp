#include "core/playback/PlayOrder.h"

#include <cstdlib>

namespace iconsequence {

namespace {

/// Finds the pattern's place again after the order was edited: the nearest place that still plays it.
std::optional<int> placeInOrder(const Song& song, const PlayPosition& position)
{
    if (!position.orderIndex)
        return std::nullopt;
    std::optional<int> nearest;
    for (int index = 0; index < static_cast<int>(song.order.size()); ++index) {
        if (song.order[index] != position.pattern)
            continue;
        if (!nearest || std::abs(index - *position.orderIndex) < std::abs(*nearest - *position.orderIndex))
            nearest = index;
    }
    return nearest;
}

/// Step 1 of the first pattern at or after this place that is not skipped.
std::optional<PlayPosition> patternFrom(const Song& song, int orderIndex, PlayOptions options)
{
    const int orderSize = static_cast<int>(song.order.size());
    for (int tried = 0; tried < orderSize; ++tried) {
        const int index = orderIndex + tried;
        if (index >= orderSize && !options.repeatSong)
            return std::nullopt;
        const PatternId id = song.order[index % orderSize];
        const Pattern* pattern = song.findPattern(id);
        if (pattern && playedStepCount(*pattern) > 0)
            return PlayPosition{id, index % orderSize, 0};
    }
    return std::nullopt;
}

std::optional<PlayPosition> afterPatternEnd(const Song& song, const PlayPosition& current, PlayOptions options)
{
    const Pattern* pattern = song.findPattern(current.pattern);
    const auto place = placeInOrder(song, current);
    const bool repeatsItself = options.loopPattern || !current.orderIndex;
    if (pattern && repeatsItself) {
        if (playedStepCount(*pattern) == 0)
            return std::nullopt;
        return PlayPosition{current.pattern, place, 0};
    }
    if (place)
        return patternFrom(song, *place + 1, options);
    return patternFrom(song, current.orderIndex.value_or(0), options);
}

} // namespace

PlayPosition startOfSong(const Song& song)
{
    return {song.order.at(0), 0, 0};
}

std::optional<PlayPosition> firstPlayable(const Song& song, PlayPosition wanted, PlayOptions options)
{
    const Pattern* pattern = song.findPattern(wanted.pattern);
    if (pattern && wanted.step >= 0 && wanted.step < playedStepCount(*pattern))
        return PlayPosition{wanted.pattern, placeInOrder(song, wanted), wanted.step};
    return afterPatternEnd(song, wanted, options);
}

std::optional<PlayPosition> nextPosition(const Song& song, const PlayPosition& current, PlayOptions options)
{
    PlayPosition next = current;
    ++next.step;
    return firstPlayable(song, next, options);
}

PlayPosition choosePlayStart(PlayFrom from, const PlayPosition& shown, const std::optional<PlayPosition>& stoppedAt)
{
    const bool samePlace =
        stoppedAt && stoppedAt->pattern == shown.pattern && stoppedAt->orderIndex == shown.orderIndex;
    return from == PlayFrom::whereItStopped && samePlace ? *stoppedAt : shown;
}

} // namespace iconsequence
