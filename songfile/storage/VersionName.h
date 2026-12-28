#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

/// Which version of a song a file name stands for. This is "Versions in file names" in
/// docs/spec/saving-and-export.md.
struct VersionName {
    std::string song;                  ///< What stands before the version, "Night bus". Without one, the whole name.
    std::string sign;                  ///< Between the song and the number: " v", "_" or " (". Empty without a version.
    std::uint32_t number = 0;
    std::string next;                  ///< For the next version. No name in the folder has it. It can be too long.
    std::vector<std::string> versions; ///< The names in the folder that are versions of this song, the oldest first.
};

/// All names are without their ending. The name itself may be in the folder or not. So for a new name, `versions` says
/// whether its song is there already.
VersionName versionOf(std::string_view name, const std::vector<std::string>& namesInFolder);

/// A song file as its folder shows it.
struct NamedSongFile {
    std::string name; ///< Without its ending.
    std::optional<std::filesystem::file_time_type> changed = {}; ///< Empty when it cannot be read.
};

/// One song with all its versions in a folder.
struct SongWithVersions {
    /// What stands before the version. When that is nothing, or when songs with other signs have the same, it is the
    /// whole name of the newest version, so that nobody sees two songs called "Mix".
    std::string name;
    /// Places in the list of files, the newest version last. Never empty. The highest number is the newest, and a name
    /// without a version has the number 1. Of two with the same number, it is the one that was changed last.
    std::vector<std::size_t> versions;

    std::size_t newest() const { return versions.back(); }
};

/// Puts the files of a folder together, each into exactly one song: the one with the names that versionOf() finds. The
/// songs come in the order in which their newest versions stand in the list. It asks no disk.
std::vector<SongWithVersions> songsWithVersions(const std::vector<NamedSongFile>& files);

/// What it means for a song with versions when one of its files gets a new name.
struct NewNames {
    struct File {
        std::string name;
        std::string newName;

        bool operator==(const File&) const = default;
    };

    /// The one that was asked about comes first. The other versions are here only when they get a new name with it.
    std::vector<File> files;
    /// The folder already has a song that would be one with these. Never when only one version gets another number.
    bool wouldMixSongs = false;
};

/// When only the words before the version are new, all versions get them and keep their numbers. With a new version, or
/// another sign before it, only this file is meant. The name has to be in the folder.
NewNames newNamesFor(std::string_view name, std::string_view newName, const std::vector<std::string>& namesInFolder);

} // namespace iconsequence
