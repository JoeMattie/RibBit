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

int playedStepsAt(const Song& song, int place)
{
    return playedStepCount(song, song.order[static_cast<std::size_t>(place)]);
}

/// The place must be in the song. In one with no steps, this step cannot play.
PlayPosition beginningOf(const Song& song, int place, PlayDirection direction)
{
    return {place, direction == PlayDirection::forwards ? 0 : playedStepsAt(song, place) - 1};
}

int placeAfter(int place, PlayDirection direction)
{
    return direction == PlayDirection::forwards ? place + 1 : place - 1;
}

} // namespace

PlayPosition startOfSong(const Song& song)
{
    return {song.order.empty() ? std::nullopt : std::optional(0), 0};
}

std::vector<PatternStart> startsOfPatterns(const Song& song, std::span<const Column> before)
{
    std::vector<PatternStart> starts(1);
    starts.reserve(song.order.size() + 1);
    const auto pass = [&](const Column& column) {
        const int steps = playedStepCount(song, column);
        return PatternStart{starts.back().steps + steps, starts.back().ticks + stepStartTick(steps, song.shuffle)};
    };
    for (const Column& column : before)
        starts.back() = pass(column);
    for (const Column& column : song.order)
        starts.push_back(pass(column));
    return starts;
}

bool canPlay(const Song& song, const PlayPosition& position)
{
    const auto place = position.place;
    return place && contains({0, lastPlaceOf(song)}, *place) && position.step >= 0
        && position.step < playedStepsAt(song, *place);
}

std::optional<PlayPosition> nextPlayable(
    const Song& song, int place, const PlayOptions& options, PlayDirection direction)
{
    if (song.order.empty())
        return std::nullopt;
    const PlaceRange range = playingOrder(song, place, options);
    const auto [first, last] = direction == PlayDirection::forwards ? range : PlaceRange{range.last, range.first};
    const bool endsAfterLast = !options.loopPattern && !options.repeatSong;
    const bool isAfterLast = direction == PlayDirection::forwards ? place > last : place < last;
    if (endsAfterLast && isAfterLast)
        return std::nullopt;

    int index = contains(range, place) ? place : first;
    for (int looked = range.first; looked <= range.last; ++looked) {
        if (const PlayPosition position = beginningOf(song, index, direction); canPlay(song, position))
            return position;
        if (index == last && endsAfterLast)
            return std::nullopt;
        index = index == last ? first : placeAfter(index, direction);
    }
    return std::nullopt;
}

std::optional<PlayPosition> nextPlayableAfter(
    const Song& song, int place, const PlayOptions& options, PlayDirection direction)
{
    const bool repeatsPlace = options.loopPattern && !options.group;
    return nextPlayable(song, repeatsPlace ? place : placeAfter(place, direction), options, direction);
}

/// Backwards, a break may have come in before this step. What stands behind it stays silent.
std::optional<int> nextStepInColumn(int step, int playedSteps, PlayDirection direction)
{
    const int next = direction == PlayDirection::forwards ? step + 1 : std::min(step, playedSteps) - 1;
    return next >= 0 && next < playedSteps ? std::optional(next) : std::nullopt;
}

std::optional<PlayPosition> nextStep(
    const Song& song, const PlayPosition& position, const PlayOptions& options, PlayDirection direction)
{
    const int place = position.place.value();
    if (const auto next = nextStepInColumn(position.step, playedStepsAt(song, place), direction))
        return PlayPosition{place, *next};
    return nextPlayableAfter(song, place, options, direction);
}

std::optional<PlayPosition> firstPlayable(
    const Song& song, const PlayPosition& wanted, const PlayOptions& options, PlayDirection direction)
{
    const auto place = wanted.place;
    if (!place)
        return std::nullopt;
    if (canPlay(song, wanted) && contains(playingOrder(song, *place, options), *place))
        return wanted;
    return nextPlayable(song, *place, options, direction);
}

PlayPosition choosePlayStart(PlayFrom from, const PlayPosition& shown, const std::optional<PlayPosition>& stoppedAt,
    PlayDirection direction)
{
    const bool samePlace = stoppedAt && stoppedAt->place == shown.place;
    if (from == PlayFrom::whereItStopped && samePlace)
        return *stoppedAt;
    return direction == PlayDirection::forwards ? shown : PlayPosition{shown.place, stepCount - 1};
}

bool isVeryFirst(const Song& song, const PlayPosition& position, const PlayOptions& options)
{
    const auto place = position.place;
    return place && position == nextPlayable(song, playingOrder(song, *place, options).first, options);
}

std::optional<PlayPosition> firstOfPlay(
    const Song& song, const PlayPosition& wanted, const PlayOptions& options, PlayDirection direction)
{
    const auto first = firstPlayable(song, wanted, options, direction);
    if (!first || direction == PlayDirection::forwards || !isVeryFirst(song, *first, options))
        return first;
    auto goingRound = options;
    goingRound.repeatSong = true;
    return nextPlayableAfter(song, first->place.value(), goingRound, direction);
}

} // namespace iconsequence
