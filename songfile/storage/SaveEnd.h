#pragma once

#include "core/support/Result.h"
#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace iconsequence {

/// Why a file was not saved, as far as the person can do something about it.
enum class SaveTrouble {
    none,
    nameIsTaken,     ///< Something else has this name, or has changed the song's own file. Save as or replace.
    mayNotBeChanged, ///< The file is read-only. Save as.
    driveIsNotSafe,  ///< This drive cannot rename without the risk of replacing a file. Choose another place.
    dataHasTwoNames, ///< So nothing may happen to either of them. Save the file in another place first.
    driveIsFull,     ///< Make room there. Or choose another place.
    cancelled,
    other
};

struct SaveProblem {
    SaveTrouble trouble;
    Error error; ///< For the person.
    std::optional<DiskResult> reason = {}; ///< When the disk said no, or would have. Without it, only error says why.
};

/// Why a save kept a copy of the file that it replaced.
enum class OldSongReason {
    eightTracks,    ///< Older apps cannot open what is saved now.
    beforeTrackLock ///< The instruments of its notes are not in the song any more, since Track Lock was switched on.
};

/// How a save ended, now or before the app was started.
struct SaveEnd {
    /// Whether the new file has its name. It stays decided once it is true.
    bool saved = false;
    /// False while the disk does not let us look or tidy up. All files are still there, and it is tried again.
    bool finished = true;

    std::filesystem::path file;
    SaveTrouble trouble = SaveTrouble::none; ///< When it is not saved.
    Error error{ErrorKind::cannotWrite, ""}; ///< Why it is not saved or not finished, for the person.

    /// Files of this save that stay next to it, under names that the person does not know. Say where they are, and only
    /// then call filesWereShown() of the SongKeeper or FileSaver that this came from. Until then, every start of the app
    /// says it again.
    std::vector<std::filesystem::path> leftThere;

    /// Where a copy of the file is as it was until this save. Empty when there was no reason to keep it. Tell the person.
    std::filesystem::path oldSong;
    OldSongReason oldSongReason = OldSongReason::eightTracks; ///< When there is one.

    std::optional<Checksum> content;  ///< Of the new file.
    std::optional<Checksum> replaced; ///< Of the file that had the name until then, if there was one.
    HomeThen home;                   ///< Where the file was then.
    std::filesystem::path note;      ///< The file with its note. No two saves have the same one.
    std::uint64_t number = 0;        ///< Higher than that of every earlier save in the same folder for notes.
    /// Only for Save and Save as: once it is saved, the recovery copies up to this number are dropped.
    std::optional<std::uint64_t> newestCopy;
};

/// How it ended when a file was to get another name.
struct RenameEnd {
    bool renamed = false; ///< Also when the drive takes both names for the same one and keeps the old one.
    std::filesystem::path before; ///< Its whole path until then.
    std::filesystem::path file;   ///< Its whole path now, as the drive has it.
    SaveTrouble trouble = SaveTrouble::none; ///< When it was not renamed. nameIsTaken means the new name.
    Error error{ErrorKind::cannotWrite, ""}; ///< The same, for the person.
    std::optional<DiskResult> reason = {};   ///< The same, as in SaveProblem.

    std::optional<Checksum> content; ///< What is in the file, if that was read.
    HomeThen homeBefore;             ///< Where the file was until then, and where it is now.
    HomeThen home;
};

} // namespace iconsequence
