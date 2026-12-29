#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

// The songs, sounds and presets in a home folder, or in the app's private folder, where their copies have the same
// names.

struct FilesInHome {
    std::vector<FileInFolder> files; ///< With their names from the home folder.
    bool isComplete = true;          ///< False when a folder could not be read.
};

bool isOfPerson(const FileInFolder& file); ///< A song, a sound or a preset.
bool isSong(const FileInFolder& file);
/// One of partsOfHome. Nothing for a file that is somewhere else in the home folder.
std::string_view partOf(const FileInFolder& file);
/// Nobody knows how old one without a time is. It counts as the oldest.
bool isNewer(const FileInFolder& one, const FileInFolder& other);
bool isIn(const std::filesystem::path& folder, const std::filesystem::path& file);

/// Everything in this folder. It leaves out links, because they lead to a folder that is looked at anyway, or to
/// something that does not belong to this home folder.
FilesInHome filesIn(Disk& disk, const HomeOfSongs& home, const std::string& folder, bool alsoInside);
/// All songs, sounds and presets, whatever folder they are in. This is for a folder in which nobody else has anything.
FilesInHome songsBelow(Disk& disk, const HomeOfSongs& home);
/// Those in the folders that the app uses. The newest ones come first.
std::vector<FileInFolder> songsAt(Disk& disk, const HomeOfSongs& home);
/// The same, and whether that is all.
FilesInHome allSongsAt(Disk& disk, const HomeOfSongs& home);

/// Both can be read, and the same is in them.
bool areEqual(Disk& disk, const std::filesystem::path& one, const std::filesystem::path& other);

/// Finds songs, sounds and presets by what is in them, whatever their names are. It does not read a file that is only
/// in the cloud, because that would fetch it.
class SongsByContent {
public:
    SongsByContent(Disk& disk, const HomeOfSongs& home, const std::vector<FileInFolder>& songs);

    /// What a look for one content has found.
    struct Found {
        std::string name;          ///< Of one that certainly has it. Empty when there is none.
        bool isInCloud = false;    ///< One of the same size is only there. That is a guess, so no copy may go for it.
        bool isCertain = true;     ///< False while one that could have it cannot be read.
    };
    Found find(const Checksum& content) const;
    /// The same for what is in another file.
    Found findEqual(const std::filesystem::path& file) const;
    std::string nameOf(const Checksum& content) const { return find(content).name; }
    /// Also true for one in the cloud. Nothing while nobody can tell.
    std::optional<bool> canHave(const Checksum& content) const;

private:
    Disk& disk;
    const HomeOfSongs home;
    std::multimap<std::uint64_t, std::string> names; ///< By the size.
    bool knowsAllSizes = true;
};

} // namespace iconsequence
