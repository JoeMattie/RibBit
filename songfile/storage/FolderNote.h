#pragma once

#include "songfile/storage/Disk.h"

#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

/// The folder with Songs, Exports and Sounds that one copy of the app uses. It is the one in Documents, or the one that
/// the program itself is in.
///
/// What is inside has a name that counts from there, with "/" on every system, such as "Songs/Band/Bus.rib".
struct HomeOfSongs {
    std::filesystem::path folder;
    /// Nobody else puts anything in the one in Documents. But the program may also lie on the desktop or at the top of
    /// a USB stick, with everything else there around it.
    bool isOnlyOurs = false;

    std::filesystem::path at(std::string_view name) const;
};

inline constexpr std::string_view songsInHome = "Songs";
inline constexpr std::string_view soundsInHome = "Sounds";
inline constexpr std::string_view exportsInHome = "Exports";

/// The folder of a file or folder with such a name. Empty at the top.
std::string folderOfName(std::string_view name);

/// A file could not get its own name, because another one has it.
struct NewName {
    std::string wanted;
    std::string got;

    friend bool operator==(const NewName&, const NewName&) = default;
};

/// What the app has written down in a home folder about songs and sounds from others. It lies in that folder, so it is
/// still there when the folder has been moved, or when a stick is in another computer.
struct FolderNote {
    /// Tells this home folder from every other one, also when they have the same path at different times. Empty when it
    /// has none yet.
    std::string mark;

    /// Songs and sounds that are to be brought here. It counts until it is noted that nothing is missing any more.
    struct Unfinished {
        HomeOfSongs from;
        std::string mark; ///< Of that folder, if it had one.
        std::set<std::string> files; ///< Those that are not noted as brought.
        std::vector<NewName> newNames;
    };
    std::optional<Unfinished> unfinished;

    /// What has been brought here or was left on purpose. It does not come again, even if somebody has deleted it here.
    std::set<Checksum> known;
    /// What another home folder already had from others when everything was brought from there. What somebody has
    /// changed or deleted there does not come here from an even older one.
    std::map<std::filesystem::path, std::set<Checksum>> knownThrough;

    /// Folders with songs or sounds in them, besides Songs and Sounds. An empty name is the home folder itself.
    std::set<std::string> otherFolders;
};

// Each gives one line of the note.
/// A song or a sound has been saved in this folder.
std::string savedInLine(std::string_view folder);
std::string toBringLine(const HomeOfSongs& from, std::string_view mark, const std::vector<std::string>& files);
std::string broughtLine(const NewName& name, const Checksum& content);
std::string knownThroughLine(const std::filesystem::path& home, const std::set<Checksum>& contents);
/// Nothing from there is missing any more, and all of this is known.
std::string finishedLine(const std::filesystem::path& from, const std::set<Checksum>& contents);

FolderNote folderNoteFromText(std::string_view text);

std::filesystem::path noteIn(const std::filesystem::path& home);
/// A folder without a note has an empty one. If the note cannot be read, do nothing that depends on it.
DiskResult readFolderNote(Disk& disk, const std::filesystem::path& home, FolderNote& note);
DiskResult addToFolderNote(Disk& disk, const std::filesystem::path& home, std::string_view lines);

/// Empty when it has none, or when that cannot be read.
std::string markOf(Disk& disk, const std::filesystem::path& home);
/// Gives it a mark if it has none. Empty when that fails.
std::string giveMark(Disk& disk, const std::filesystem::path& home);
/// A song or a sound has been saved in this folder. False when that could not be noted.
bool noteSavedIn(Disk& disk, const std::filesystem::path& home, const std::string& folder);

} // namespace iconsequence
