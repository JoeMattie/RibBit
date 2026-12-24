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

struct PlayOptions {
    bool loopPattern = false; ///< Repeats the pattern that is playing. Can change while playing.
    bool repeatSong = true;   ///< Goes back to the start after the last pattern. Export turns this off.
};

/// Step 1 of the first pattern in the order.
PlayPosition startOfSong(const Song& song);

/// True when the pattern is in the song and the step comes before its first pattern break.
bool canPlay(const Song& song, const PlayPosition& position);

/// The first step that really plays when playback is asked to start at `wanted`.
/// A step on or after a pattern break becomes step 1 of the same pattern. A pattern with no steps is
/// skipped, or ends playback when it is looped. Empty when nothing can play.
std::optional<PlayPosition> firstPlayable(const Song& song, PlayPosition wanted, PlayOptions options);

/// The step that plays after this one. Empty at the end of a song that does not repeat, and when
/// nothing can play. Copes with a song that was edited since `current` was played.
std::optional<PlayPosition> nextPosition(const Song& song, const PlayPosition& current, PlayOptions options);

/// What the "play from the start of the pattern" toggle chooses.
enum class PlayFrom { patternStart, whereItStopped };

/// Where Play should start. `shown` is step 1 of the pattern on screen. `stoppedAt` is the last
/// playhead, or empty after a rewind.
PlayPosition choosePlayStart(PlayFrom from, const PlayPosition& shown, const std::optional<PlayPosition>& stoppedAt);

} // namespace iconsequence
