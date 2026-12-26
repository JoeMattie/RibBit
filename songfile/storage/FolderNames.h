#pragma once

#include "songfile/storage/Disk.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace iconsequence {

/// A folder of songs, as the note in another one names it. Somebody may give that other one away, and nobody should
/// read in it what the user is called or what the e-mail address is. Most paths have the user's name in them, and the
/// folder of a cloud can have the address.
struct NotedFolder {
    /// "{Documents}/RibBit" or "{User}/Downloads/RibBit". A folder that is in neither of them has its whole path. In
    /// the place of a name that tells who somebody is, there is a fingerprint of it, such as {0123456789abcdef}.
    std::string name;
    /// Tells on which account on which computer {Documents}, {User} and the fingerprints count. Empty with a whole path
    /// that has none of them.
    std::string account;

    friend bool operator==(const NotedFolder&, const NotedFolder&) = default;
};

/// The folders of the user who runs the app.
struct UserFolders {
    std::filesystem::path user; ///< The one with everything of this user in it.
    std::filesystem::path documents; ///< This can be somewhere else.
    std::filesystem::path places; ///< In the app's private folder, for what counts only on this account.
};

/// What a person can read of a path that may come from a note.
struct ReadablePath {
    std::filesystem::path folder;
    bool isOfOtherAccount = false; ///< Then the path begins at the folder of that user.
    bool isCut = false; ///< The rest has a fingerprint, and nobody can list the folder around it.
};
ReadablePath readablePartOf(const std::filesystem::path& path);

/// Names folders for a note and finds them again. On another account or another computer it does not find them, also if
/// the user there has the same name.
class FolderNames {
public:
    FolderNames(Disk& disk, UserFolders folders);

    /// Call this before anything is noted. Until it has worked once on this account, no folder in {Documents} or
    /// {User} is found again.
    DiskResult makeMark();
    /// Where the mark is, and why it could not be read. done also when this account has none yet.
    std::pair<std::filesystem::path, DiskResult> markFile() const { return {file, markRead}; }

    NotedFolder nameOf(const std::filesystem::path& folder) const;
    /// Nothing for a folder of another account. For a fingerprint, this looks for the name in the folder around it. If
    /// it is not there, the fingerprint stays in the path.
    std::optional<std::filesystem::path> find(const NotedFolder& noted) const;

private:
    struct Word {
        std::string_view word;
        std::filesystem::path stands;
    };

    bool tellsWho(const std::string& name) const;
    std::string fingerprintOf(const std::string& name) const;
    std::string withFingerprints(const std::string& rest) const;
    std::string wholePath(const std::filesystem::path& folder) const;
    std::filesystem::path follow(std::filesystem::path folder, const std::filesystem::path& rest) const;

    Disk& disk;
    const std::filesystem::path file; ///< With the mark and the key in it.
    const std::filesystem::path user;
    std::vector<Word> words;
    std::string mark; ///< Of this account. It is a random one and has nothing to do with the user.
    /// No note has it. Without it nobody can calculate back from a fingerprint, or try whether one fits a name. Its
    /// 32 letters are as good as 150 random bits.
    std::string key;
    DiskResult markRead;
};

} // namespace iconsequence
