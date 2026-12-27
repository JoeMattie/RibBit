#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

#include <filesystem>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace iconsequence {

/// A file or folder inside a home folder. This is still right when the home folder has been moved, or when its stick
/// has another drive letter.
struct PlaceInHome {
    std::string mark; ///< Of the home folder. Another stick with the same letter has another one.
    std::string name;

    friend bool operator==(const PlaceInHome&, const PlaceInHome&) = default;
};

/// The rest of this path, with "/", when it begins with the folder. No disk is asked.
std::optional<std::string> nameBelow(const std::filesystem::path& folder, const std::filesystem::path& path);

/// The name from the home folder, with "/". Nothing when the path is not inside. Links are followed for both.
std::optional<std::string> nameInHome(Disk& disk, const std::filesystem::path& home, const std::filesystem::path& path);

/// The home folder of any copy of the app that has this folder in it. Empty when there is none. Nothing when nobody can
/// say.
std::optional<std::filesystem::path> homeAround(Disk& disk, std::filesystem::path folder,
                                                int mostFoldersUp = std::numeric_limits<int>::max());

/// Whether a file is somewhere in this folder, also when another path leads to one of them, such as a mapped drive.
/// Nothing when nobody can say.
std::optional<bool> isFileInFolder(Disk& disk, const std::filesystem::path& folder, const std::filesystem::path& file);

/// Notes where files are, and finds them again at a later start. Any thread may use it.
class Places {
public:
    /// Without a home folder it notes nothing, and every path stays as it is.
    Places(Disk& disk, std::filesystem::path home);

    /// Nothing for a file outside the home folder. Then its path has to do.
    std::optional<PlaceInHome> placeOf(const std::filesystem::path& file);

    /// Where a file is now that had this path and this place when it was noted. Nothing when its home folder is not
    /// there any more, but another one in the same place.
    std::optional<std::filesystem::path> find(const std::filesystem::path& path, const PlaceInHome& place);

private:
    std::optional<std::string> nameOf(const std::filesystem::path& file);
    std::string markOfHome();

    Disk& disk;
    const std::filesystem::path home;
    std::mutex mutex; ///< Nobody holds it while a drive is asked, so that a slow one holds up only who has to ask it.
    // Recovery copies are written all the time and must not wait for a slow drive each time. So it is asked only once,
    // and when that fails, only now and then. Until it works, the whole path has to do.
    std::string mark;
    int asked = 0;
    std::map<std::filesystem::path, std::optional<std::string>> names;
};

} // namespace iconsequence
