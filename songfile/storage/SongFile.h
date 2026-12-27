#pragma once

#include "core/model/Song.h"
#include "core/support/Result.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/ReadReport.h"
#include "songfile/format/SoundRules.h"
#include "songfile/storage/Disk.h"

#include <filesystem>
#include <string>
#include <vector>

namespace iconsequence {

struct SongFromFile {
    Song song;
    ReadReport report;
    std::filesystem::path file;
    Checksum content; ///< When the file has another one later, something else has changed it.
    std::string drive; ///< Its number. Empty when nobody knows.
};

/// Never changes the file. An Error says why the song could not be opened. Use another thread than the screen's.
Result<SongFromFile> openSongFile(Disk& disk, const std::filesystem::path& file, const SoundRules& rules);

struct SongInFolder {
    std::filesystem::path file;
    std::filesystem::file_time_type changed;
    std::filesystem::path leadsTo = {}; ///< The file in another place, if this one is only a link to it.
};

/// The newest first. A folder that is not there has no songs, but one on a drive that is out cannot be read. Use
/// another thread than the screen's.
Result<std::vector<SongInFolder>> listSongs(Disk& disk, const std::filesystem::path& folder);

/// For the person who wants to open a file of ours that the app could not read.
Error whyNotRead(DiskResult why, const FileKind& kind);

/// Reads a file of ours, but not one that is too big.
Result<std::string> readWholeFile(Disk& disk, const std::filesystem::path& file, const FileKind& kind);

} // namespace iconsequence
