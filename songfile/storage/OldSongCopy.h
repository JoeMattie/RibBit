#pragma once

#include "core/model/Song.h"
#include "core/support/Result.h"
#include "songfile/format/SoundRules.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/SafeSave.h"
#include "songfile/storage/SaveEnd.h"

#include <filesystem>
#include <string>

namespace iconsequence {

/// The copy that a save leaves beside the song, with exactly what was in the file.
struct OldSongCopy {
    std::filesystem::path file; ///< Empty when there was no reason for one.
    OldSongReason reason = OldSongReason::eightTracks;
};

/// Some songs cannot be brought back from what replaces them. So before a save replaces such a file, it gets a copy
/// beside it. Without the copy, the save must not go on.
/// - A song with 8 tracks, "Night loop (8 tracks).rib", because older apps cannot open what is saved now.
/// - A song whose notes lose their instruments through Instrument Track Lock Mode, "Night loop (before lock mode).rib".
///   Switching the mode off again does not bring them back.
///
/// `contents` is what is in the file. `trackLockChanges` says that the mode is on in what replaces it, or has been on
/// since. Nothing that is there already is ever replaced.
Result<OldSongCopy> keepOldSong(Disk& disk, SafeSave& saves, const std::filesystem::path& file,
                                const std::string& contents, bool trackLockChanges, const SoundRules& rules);

} // namespace iconsequence
