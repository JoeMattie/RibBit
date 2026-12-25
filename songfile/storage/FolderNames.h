#pragma once

#include "songfile/storage/Disk.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

/// A folder of songs, as the note in another one names it. Somebody may give that other one away, and nobody should
/// read in it what the user is called. Most paths have the user's name in them.
struct NotedFolder {
    /// "{Documents}/RibBit" or "{User}/Downloads/RibBit". A folder that is in neither of them has its whole path.
    std::string name;
    /// Tells from which account on which computer {Documents} and {User} are. Empty with a whole path.
    std::string account;

    friend bool operator==(const NotedFolder&, const NotedFolder&) = default;
};

/// The folders of the user who runs the app.
struct UserFolders {
    std::filesystem::path user; ///< The one with everything of this user in it.
    std::filesystem::path documents; ///< This can be somewhere else.
    std::filesystem::path places; ///< In the app's private folder, for what counts only on this account.
};

/// Names folders for a note and finds them again. On another account or another computer it does not find them, also if
/// the user there has the same name.
class FolderNames {
public:
    FolderNames(Disk& disk, UserFolders folders);

    /// Call this before anything is noted. Until it has worked once on this account, no folder in {Documents} or
    /// {User} is found again.
    DiskResult makeMark();

    NotedFolder nameOf(const std::filesystem::path& folder) const;
    /// Nothing for a folder of another account.
    std::optional<std::filesystem::path> find(const NotedFolder& noted) const;

private:
    struct Word {
        std::string_view word;
        std::filesystem::path stands;
    };

    Disk& disk;
    const std::filesystem::path markFile;
    std::vector<Word> words;
    std::string mark; ///< Of this account. It is a random one and has nothing to do with the user.
};

} // namespace iconsequence
