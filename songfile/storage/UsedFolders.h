#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

#include <filesystem>
#include <string>
#include <vector>

namespace iconsequence {

struct UsedFolder {
    HomeOfSongs home;
    std::string mark;
    /// False when its drive is not there, somebody has moved it, or another stick has the same letter now.
    bool isThere = false;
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

    /// This home folder is in use now, also if nothing is saved in it. So the app knows when somebody has moved it. It
    /// must have a mark.
    bool isHere(const HomeOfSongs& home);

    /// The one that was used last comes first.
    std::vector<UsedFolder> newestFirst();

private:
    bool addAtEnd(const HomeOfSongs& home, const std::string& mark);

    Disk& disk;
    const std::filesystem::path file;
};

} // namespace iconsequence
