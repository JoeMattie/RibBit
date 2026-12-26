#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNames.h"

#include <filesystem>
#include <optional>
#include <vector>

namespace iconsequence {

/// What has become of a file from the home folder of another copy of the app.
struct SongPlace {
    enum class Is {
        asBefore,   ///< It is not noted that it was brought over.
        here,       ///< It was brought over, as `file`. Somebody can have changed that one since then.
        gone,       ///< It was brought over, but the file here is deleted, or has another name or place now.
        nobodyKnows ///< Something cannot be read just now. This is no answer, so look again later.
    };
    Is is = Is::asBefore;
    std::filesystem::path file = {}; ///< Only for here.
};

/// Only what bringing over has noted last about this very file counts, and never that two songs are equal. This changes
/// nothing. Call it on another thread than the screen's.
SongPlace placeOfSong(Disk& disk, const std::filesystem::path& home, const UserFolders& user,
                      const std::filesystem::path& file);

/// The names of all files here that are noted to have come from this one, in whatever state. Nothing when nobody can
/// say. Somebody can have deleted them.
std::optional<std::vector<std::filesystem::path>> filesFrom(Disk& disk, const std::filesystem::path& home,
                                                            const UserFolders& user, const std::filesystem::path& file);

/// Whether this path, which led to no other file when the app noted it, does so now, because somebody has put a link
/// there. For a file in this home folder, a folder around it counts, too.
bool leadsElsewhere(Disk& disk, const std::filesystem::path& home, const std::filesystem::path& file);

/// Whether a file is in the home folder of another copy of the app. Nothing when nobody can say.
std::optional<bool> isInOtherHome(Disk& disk, const std::vector<std::filesystem::path>& ownHomes,
                                  const std::filesystem::path& homeInDocuments, const std::filesystem::path& file);

} // namespace iconsequence
