#pragma once

#include "core/model/Song.h"
#include "core/support/Result.h"
#include "export/render/SongRender.h"

#include <array>
#include <optional>
#include <vector>

namespace iconsequence {

/// The tracks that MUTE and SOLO silence from the first step to the last. No automation note opens them.
std::array<bool, trackCount> alwaysSilentTracks(const Song& song);

/// The tracks that a file leaves out, although they have notes that play. They count from 0, the first one first.
struct LeftOutTracks {
    std::vector<int> muted;       ///< Also when another track is on solo besides.
    std::vector<int> throughSolo; ///< Silent only because another track is on solo.
};
LeftOutTracks leftOutTracks(const Song& song);

/// The song without the notes and stops of the tracks that MUTE, SOLO or their own volume of 0 silences. It sounds the
/// same to the last sample, but such a track cannot hold up the end any more. Breaks stay, because they end the pattern
/// in playback too. An effect with a volume of 0 goes away for the same reason. A track that is never heard keeps its
/// notes only when a compressor or a pumper goes by them and turns down something that is.
Song withoutSilentTracks(Song song);

/// Why there is nothing to make a sound file of in this song, or in this part of it. Empty when there is. It is quick, so
/// ask before the person chooses a name.
std::optional<Error> whyNothingToExport(const Song& song, std::optional<PositionRange> positions = {});

/// The same for a file with only the notes, where no volume counts.
std::optional<Error> whyNoNotesToExport(const Song& song, std::optional<PositionRange> positions = {});

} // namespace iconsequence
