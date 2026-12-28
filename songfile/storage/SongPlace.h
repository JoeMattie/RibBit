#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNames.h"

#include <filesystem>
#include <optional>
#include <vector>

namespace iconsequence {

/// Where the file of a recovered song is now.
struct SongPlace {
    enum class Is {
        asBefore,   ///< Not in this home folder, and it is not noted that it was brought over.
        here,       ///< In this home folder, as `file`. Somebody can have changed it since it was brought over.
        gone,       ///< It was here, but is deleted or renamed. Or a link to another file is in its place now.
        nobodyKnows ///< Something cannot be read just now. This is no answer, so look again later.
    };
    Is is = Is::asBefore;
    std::filesystem::path file = {}; ///< Only for here.
};

/// For a file that is not in this home folder, only what bringing over has noted last about this very file counts, and
/// never that two songs are equal. This changes nothing. Call it on another thread than the screen's.
SongPlace placeOfSong(Disk& disk, const std::filesystem::path& home, const UserFolders& user,
                      const std::filesystem::path& file);

/// Whether this is still the file of a recovered song, right before a save replaces it. Since the look for it, somebody
/// can have put a link to another file there, and that one can even be equal. Not whether it has come here since then:
/// the person has agreed to replace this one. Also false when nobody can say.
bool isStillThere(Disk& disk, const std::filesystem::path& home, const std::filesystem::path& file);

/// The names of all files here that are noted to have come from this one, in whatever state. Nothing when nobody can
/// say. Somebody can have deleted them.
std::optional<std::vector<std::filesystem::path>> filesFrom(Disk& disk, const std::filesystem::path& home,
                                                            const UserFolders& user, const std::filesystem::path& file);

/// Whether a file is in the home folder of another copy of the app. Nothing when nobody can say.
std::optional<bool> isInOtherHome(Disk& disk, const std::vector<std::filesystem::path>& ownHomes,
                                  const std::filesystem::path& homeInDocuments, const std::filesystem::path& file);

} // namespace iconsequence
