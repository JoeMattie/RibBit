#pragma once

#include "core/model/Song.h"
#include "core/playback/PlaceInPattern.h"
#include "core/playback/Timing.h"

#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

/// A step in the song.
struct PlayPosition {
    /// The column, counted from 0. Empty when it is no longer in the song.
    std::optional<int> place;
    int step = 0;

    friend bool operator==(const PlayPosition&, const PlayPosition&) = default;
};

/// Places next to each other in the playing order, counted from 0. Both ends belong to it.
struct PlaceRange {
    int first = 0;
    int last = 0;

    friend bool operator==(const PlaceRange&, const PlaceRange&) = default;
};

/// These can change while playing. What plays now goes on to the end of its patterns all the same.
struct PlayOptions {
    bool loopPattern = false; ///< Repeats the group, or without one the place that is playing.
    bool repeatSong = true;   ///< Goes back to the start after the last pattern. Export turns this off.
    /// What loopPattern repeats. It may be a single place. The next pattern comes from here, wherever
    /// the one before was.
    std::optional<PlaceRange> group = {};

    friend bool operator==(const PlayOptions&, const PlayOptions&) = default;
};

/// Step 1 of the first column.
PlayPosition startOfSong(const Song& song);

/// Of each place in the playing order, and at last where the song ends. `before` comes before the first one, when the
/// song is a part of another one. It allocates memory.
std::vector<PatternStart> startsOfPatterns(const Song& song, std::span<const Column> before = {});

/// True when the place is in the song and the step comes before the first pattern break in any of its rows.
bool canPlay(const Song& song, const PlayPosition& position);

// Backwards, a place begins with its last step before a break, and the place before it comes next.

/// The step with which the first place begins that can play, looking from this place on and through the playing order
/// once. The playing order is the whole song, or with loopPattern the group or this one place. A place outside it, such
/// as the one after the last, stands for the first place in it, or backwards for the last one.
/// Empty when nothing can play, and at the end of a song that does not repeat.
std::optional<PlayPosition> nextPlayable(
    const Song& song, int place, const PlayOptions& options, PlayDirection direction = PlayDirection::forwards);

/// The same, for when the pattern at this place has ended.
std::optional<PlayPosition> nextPlayableAfter(
    const Song& song, int place, const PlayOptions& options, PlayDirection direction = PlayDirection::forwards);

/// The step that plays after this one in a column with so many steps. Empty at the end of the column.
std::optional<int> nextStepInColumn(int step, int playedSteps, PlayDirection direction);

/// The step that plays after this one, in the same column or another one. The position must be in the song.
std::optional<PlayPosition> nextStep(const Song& song, const PlayPosition& position, const PlayOptions& options,
    PlayDirection direction = PlayDirection::forwards);

/// The first step that really plays when playback is asked to start at `wanted`.
/// On or after a pattern break, it is the one with which the same place begins. A place with no steps is
/// skipped, and so is one outside the group that loops. Empty when nothing can play.
std::optional<PlayPosition> firstPlayable(const Song& song, const PlayPosition& wanted, const PlayOptions& options,
    PlayDirection direction = PlayDirection::forwards);

/// What the "play from the start of the pattern" toggle chooses.
enum class PlayFrom { patternStart, whereItStopped };

/// Where Play should start. `shown` is step 1 of the pattern on screen. `stoppedAt` is the last
/// playhead, or empty after a rewind. Backwards, a pattern starts at its end.
PlayPosition choosePlayStart(PlayFrom from, const PlayPosition& shown, const std::optional<PlayPosition>& stoppedAt,
    PlayDirection direction = PlayDirection::forwards);

/// Whether this is the first step that plays in the song, or in what Loop repeats.
bool isVeryFirst(const Song& song, const PlayPosition& position, const PlayOptions& options);

/// The step with which Play begins when it should start at `wanted`: see firstPlayable(). But nothing stands before the
/// very first step of the playing order, so backwards Play begins at the end from there.
std::optional<PlayPosition> firstOfPlay(
    const Song& song, const PlayPosition& wanted, const PlayOptions& options, PlayDirection direction);

} // namespace iconsequence
