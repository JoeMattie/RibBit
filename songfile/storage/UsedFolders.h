#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace iconsequence {

struct UsedFolder {
    HomeOfSongs home;
    std::string mark;
    /// False when its drive is not there, somebody has moved it, or another stick has the same letter now.
    bool isThere = false;
    /// The larger it is, the later something was saved in this folder. It begins at 1.
    std::size_t turn = 0;
    /// Songs are in it, but the app has only run there. Nobody has saved or deleted anything in the app, brought songs
    /// there or said No.
    bool wasOnlyStarted = false;
    std::string drive = {}; ///< The number of the drive that it was on. Empty when nobody knows.
};

/// The home folders in which songs and sounds were saved on this computer, so that a new copy of the app knows from
/// where to bring them. This is one small file in the app's private folder. It is not in the settings, because a
/// running copy of the app knows those only as they were at its start. So it would write back an old list, without the
/// folders that another copy has added since.
class UsedFolders {
public:
    UsedFolders(Disk& disk, std::filesystem::path file);

    /// Call this after a song or a sound was saved, but not after an export: somebody who only looks into an old copy
    /// of the app and exports a song has not gone back to it. A file outside the home folder changes nothing. False
    /// when it could not be noted. The next save tries again.
    bool savedIn(const HomeOfSongs& home, const std::filesystem::path& file);
    /// The same in the folder of another copy of the app. Nobody has gone back to that one, so it keeps its turn.
    bool savedInOther(const HomeOfSongs& home, const std::filesystem::path& file);

    /// Call this before songs are brought into this home folder, and when somebody has deleted one there. It counts
    /// like a save, because the next copy of the app has to know from there what has come and what is gone on purpose.
    bool isInUse(const HomeOfSongs& home);
    /// The same when somebody does not want songs of another copy of the app in this home folder.
    bool saidNo(const HomeOfSongs& home);

    /// Whether anybody has ever said No, also in a folder that is gone now. True when nobody can tell.
    bool hasNo();

    /// The app runs in this home folder. If there are songs in it and it is not on the list yet, it gets its turn from
    /// now on. Later starts do not count: somebody can also just look into an old copy of the app. But if the folder
    /// has been moved, this notes the new place.
    ///
    /// If somebody has made a copy of a home folder, this one gets a mark of its own, because from now on they are two
    /// different ones. That is certain when both are there. When the drive of the other one is out, or when another
    /// drive has its letter now, nobody can tell a copy from a folder that was moved, so it counts as a copy. The one
    /// in Documents does not get a turn from this. Every copy of the app looks there anyway, after all others.
    ///
    /// For the folder of another copy of the app, a new mark comes with the lowest turn.
    bool isHere(const HomeOfSongs& home, bool isOfAnotherCopy = false);

    /// Whether the mark of this folder certainly belongs to it alone. Changes nothing. So it is false for a folder that
    /// somebody has moved or copied, until isHere() has noted that.
    bool isOnlyHere(const std::filesystem::path& home);

    /// Whether every use of the folder with this mark in this place was on the drive that is there now. If not, or if
    /// nobody can tell, it can have been on another stick with the same letter.
    bool isAlwaysOnThisDrive(const HomeOfSongs& home, const std::string& mark);

    /// Whether the list can be read. done also when there is none yet.
    DiskResult look();
    /// The one that was used last comes first. Nothing when the list cannot be read just now.
    ///
    /// A stick can have another letter now. If the app runs in a home folder on it, name that one here. Then the others
    /// on the same stick are found, too.
    std::optional<std::vector<UsedFolder>> newestFirst(const std::filesystem::path& runsIn = {});

private:
    bool addAtEndWithMark(const HomeOfSongs& home, bool hasNo);
    std::string ownMarkOf(const HomeOfSongs& home);

    Disk& disk;
    const std::filesystem::path file;
};

} // namespace iconsequence
