#pragma once

#include "core/model/Song.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace iconsequence {

/// Which tracks MUTE and SOLO silence. A track is on solo with its own button or with that of its group. While any is,
/// those that are not are silent. Mute wins over solo, whichever of the two buttons it is. The mixer goes by this, and
/// so should everything that shows or names the silent tracks.
inline std::array<bool, trackCount> silentTracks(
    const std::array<TrackSettings, trackCount>& tracks, const std::array<TrackGroupSettings, rowCount>& groups)
{
    const bool anySolo =
        std::ranges::any_of(tracks, &TrackSettings::solo) || std::ranges::any_of(groups, &TrackGroupSettings::solo);
    std::array<bool, trackCount> silent{};
    for (std::size_t track = 0; track < silent.size(); ++track) {
        const TrackGroupSettings& group = groups[static_cast<std::size_t>(rowOf(static_cast<int>(track)))];
        const bool isSolo = tracks[track].solo || group.solo;
        silent[track] = tracks[track].mute || group.mute || (anySolo && !isSolo);
    }
    return silent;
}

inline std::array<bool, trackCount> silentTracks(const Song& song)
{
    return silentTracks(song.tracks, song.trackGroups);
}

} // namespace iconsequence
