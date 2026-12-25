#pragma once

#include "core/support/Result.h"
#include "songfile/format/SoundRules.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/SafeSave.h"

#include <filesystem>
#include <string>

namespace iconsequence {

/// Older apps cannot open what is saved now. So before a save replaces a song with 8 tracks, that file gets a copy beside
/// it, "Night loop (8 tracks).rib". Without the copy, the save must not go on.
///
/// `contents` is what is in the file. Gives the name of the copy, which holds exactly the same. Empty when this is no
/// song with 8 tracks. Nothing that is there already is ever replaced.
Result<std::filesystem::path> keepOldSong(Disk& disk, SafeSave& saves, const std::filesystem::path& file,
                                          const std::string& contents, const SoundRules& rules);

} // namespace iconsequence
