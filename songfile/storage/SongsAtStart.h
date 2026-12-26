#pragma once

#include "songfile/storage/BringOver.h"
#include "songfile/storage/SpareCopies.h"
#include "songfile/storage/UsedFolders.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <vector>

namespace iconsequence {

/// No start could ever read these, and now they are not there any more.
struct GoneUnread {
    HomeOfSongs from;
    std::vector<std::filesystem::path> files;
};

/// Where songs can still come from. When there is neither lost nor elsewhere, nothing is left to do at this start.
struct NextSongs {
    std::optional<SongsToBringBack> lost; ///< Ask, or bring them back if somebody has agreed to that before.
    /// Ask or bring them over, as it says. If it says neither, tell what is not readable.
    std::optional<SongsElsewhere> elsewhere = {};
    std::vector<GoneUnread> goneUnread = {}; ///< Say it once, for each home folder.
    /// One of the app's own lists cannot be read, so nobody can say from where songs can come or which ones were deleted
    /// on purpose. Say so. The next start looks again.
    std::optional<NotBrought> unreadableList = {};
    /// Another running copy of the app, or something that could not be read or written just now. Try again in a while.
    bool isAnotherAtWork = false;
};

/// What the app does at its start so that no song is left behind in the home folder of another copy of the app. This
/// is "Bringing songs over" and "Spare copies" in docs/spec/saving-and-export.md.
///
/// All home folders of this user stand in one row, the one that was used last first, and the one in Documents at the
/// end if nobody has used it since. The app is done with one of them when nothing in it is missing here, or when
/// somebody has answered No. Only then does it look into the next one. Otherwise a song that somebody deleted on
/// purpose could come from an older folder.
///
/// Use it like BringOver, and on the same thread as the SpareCopies.
class SongsAtStart {
public:
    /// The spare copies are the ones for this home folder.
    SongsAtStart(Disk& disk, SpareCopies& spare, HomeOfSongs home, HomeOfSongs inDocuments, UserFolders user,
                 std::filesystem::path usedFolders);

    /// Set these first.
    std::function<bool(const std::filesystem::path&)> isOnRemovableDrive;
    bool mustAsk = false; ///< Nothing comes without asking, whatever is in the home folder.

    /// Do what it says, and call it again until nothing is left, or somebody wants to decide later.
    NextSongs next(const GoOn& goOn = {});

    // These do the same as the functions of the two classes, and note that this home folder is in use.
    BroughtOver bring(const SongsElsewhere& found, const GoOn& goOn = {});
    LeftThere leaveThere(const SongsElsewhere& found);
    BroughtBack bringBack(const SongsToBringBack& songs, const GoOn& goOn = {});
    DiskResult drop(const SongsToBringBack& songs);
    /// Call it when somebody has deleted a song in the app. The next copy of the app must hear of that before it finds
    /// the same song in another folder.
    bool forget(const std::filesystem::path& song, const std::optional<Checksum>& content,
                const std::optional<HomeThen>& then = {});

private:
    Disk& disk;
    SpareCopies& spare;
    const HomeOfSongs home;
    const HomeOfSongs inDocuments;
    const UserFolders user;
    const std::filesystem::path listOfHomes;
    UsedFolders homes;
    bool hasWaited = false; ///< Once is enough. After that, the app goes on without what it could not find out.
};

} // namespace iconsequence
