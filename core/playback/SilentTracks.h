#pragma once

#include "core/model/Song.h"

#include <algorithm>
#include <array>

namespace iconsequence {

/// Which tracks MUTE and SOLO silence. While any track is on solo, those without it are silent, and mute wins
/// over solo. The mixer goes by this, and so should everything that shows or names the silent tracks.
inline std::array<bool, trackCount> silentTracks(const std::array<TrackSettings, trackCount>& tracks)
{
    const bool anySolo = std::ranges::any_of(tracks, &TrackSettings::solo);
    std::array<bool, trackCount> silent{};
    std::ranges::transform(tracks, silent.begin(),
        [anySolo](const TrackSettings& track) { return track.mute || (anySolo && !track.solo); });
    return silent;
}

} // namespace iconsequence
