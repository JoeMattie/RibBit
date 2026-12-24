#pragma once

#include "core/model/Song.h"

#include <optional>

namespace iconsequence {

/// A step in the song.
struct PlayPosition {
    PatternId pattern{};
    /// Where the pattern stands in the playing order. Empty when it is played on its own, outside the order.
    std::optional<int> orderIndex;
    int step = 0;

    friend bool operator==(const PlayPosition&, const PlayPosition&) = default;
};

/// Places next to each other in the playing order, counted from 0. Both ends belong to it.
struct PlaceRange {
    int first = 0;
    int last = 0;

    friend bool operator==(const PlaceRange&, const PlaceRange&) = default;
};

/// These can change while playing. What plays now goes on to the end of its pattern all the same.
struct PlayOptions {
    bool loopPattern = false; ///< Repeats the group, or without one the place that is playing.
    bool repeatSong = true;   ///< Goes back to the start after the last pattern. Export turns this off.
    /// What loopPattern repeats. It may be a single place. The next pattern comes from here, wherever
    /// the one before was.
    std::optional<PlaceRange> group = {};
};

/// Step 1 of the first pattern in the order.
PlayPosition startOfSong(const Song& song);

/// True when the pattern is in the song and the step comes before its first pattern break.
bool canPlay(const Song& song, const PlayPosition& position);

/// Step 1 of the first pattern that can play, looking from this place on and through the playing order
/// once. The playing order is the whole song, or with loopPattern the group or this one place. A place
/// outside it, such as the one after the last, stands for the first place in it.
/// Empty when nothing can play, and at the end of a song that does not repeat.
std::optional<PlayPosition> nextPlayable(const Song& song, int place, const PlayOptions& options);

/// The same, for when the pattern at this place has ended.
std::optional<PlayPosition> nextPlayableAfter(const Song& song, int place, const PlayOptions& options);

/// The first step that really plays when playback is asked to start at `wanted`.
/// A step on or after a pattern break becomes step 1 of the same pattern. A pattern with no steps is
/// skipped, and so is a place outside the group that loops. Empty when nothing can play.
std::optional<PlayPosition> firstPlayable(const Song& song, const PlayPosition& wanted, const PlayOptions& options);

/// What the "play from the start of the pattern" toggle chooses.
enum class PlayFrom { patternStart, whereItStopped };

/// Where Play should start. `shown` is step 1 of the pattern on screen. `stoppedAt` is the last
/// playhead, or empty after a rewind.
PlayPosition choosePlayStart(PlayFrom from, const PlayPosition& shown, const std::optional<PlayPosition>& stoppedAt);

} // namespace iconsequence
