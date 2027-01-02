#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNames.h"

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
    /// The mark in its note, when somebody knows it who has not read that note. While its drive is out, only this tells
    /// that it is the same folder as one with another path, such as a mapped drive has.
    std::string mark = {};
    IgnoreFile isShippedTemplate = nullptr; ///< Only for deciding whether Songs contains a person's work.

    std::filesystem::path at(std::string_view name) const;
};

inline constexpr std::string_view songsInHome = "Songs";
inline constexpr std::string_view soundsInHome = "Sounds";
inline constexpr std::string_view effectsInHome = "Effects"; ///< The presets, with a folder for each kind of effect.
inline constexpr std::string_view exportsInHome = "Exports";
/// Those with something that a person has made here.
inline constexpr std::string_view partsOfHome[]{songsInHome, soundsInHome, effectsInHome};

/// The folder of a file or folder with such a name. Empty at the top.
std::string folderOfName(std::string_view name);
/// Whether it is one of partsOfHome, or something in it.
bool isInPartOfHome(std::string_view name);

/// A file could not get its own name, because another one has it.
struct NewName {
    std::string wanted;
    std::string got;

    friend bool operator==(const NewName&, const NewName&) = default;
};

/// What the app has written down in a home folder about songs, sounds and presets from others. It lies in that folder,
/// so it is still there when the folder has been moved, or when a stick is in another computer.
struct FolderNote {
    /// Tells this home folder from every other one, also when they have the same path at different times. Empty when it
    /// has none yet.
    std::string mark;
    std::set<std::string> marksBefore; ///< Of the folder from which somebody has copied this one.

    /// Files that are to be brought here. It counts until it is noted that nothing is missing any more.
    struct Unfinished {
        NotedFolder from;
        bool isOnlyOurs = false; ///< As in HomeOfSongs.
        std::string mark; ///< Of that folder, if it had one.
        bool isAgreed = false; ///< Nobody has to be asked any more before they come.
        std::map<std::string, Checksum> files; ///< Those that are not noted as brought.
        /// Files and folders there of which nobody could say whether they are missing here.
        std::set<std::string> notReadable;
        std::set<Checksum> contents; ///< Of all files that were ever on this list.
        std::vector<NewName> names;  ///< Those that have come, also with the name that they had.
    };
    std::optional<Unfinished> unfinished;

    /// What has been brought here or was left on purpose. It does not come again, even if somebody has deleted it here.
    std::set<Checksum> known;
    /// One file that has come from another home folder.
    struct Brought {
        NotedFolder from;      ///< That folder. Empty when the note does not say it.
        std::string nameThere; ///< As in HomeOfSongs, and so is the next one.
        std::string name;
        Checksum content;
    };
    std::vector<Brought> brought; ///< The last one has come last.
    /// What another home folder already had from others. What somebody has changed or deleted there does not come here
    /// from an even older one.
    struct KnownThrough {
        NotedFolder home;
        std::string mark; ///< Of that folder, if it had one.
        std::set<Checksum> contents;
    };
    std::vector<KnownThrough> knownThrough;

    /// Somebody did not want what was in this folder. These songs may still come from others, because when a folder is
    /// away, this answer can also mean that nobody can get them from there.
    struct Refused {
        NotedFolder home;
        std::string mark; ///< Of that folder, if it had one.
        std::set<Checksum> contents;
        std::set<std::string> notReadable; ///< Files and folders there. An empty name is the whole home folder.
    };
    std::vector<Refused> refused;
    /// The same answer, but given in another copy of the app, from which songs came or could have come.
    std::vector<Refused> refusedThrough;

    /// Folders with songs, sounds or presets in them, besides partsOfHome. An empty name is the home folder itself.
    std::set<std::string> otherFolders;
};

// Each gives one line of the note.
/// A song or a sound has been saved in this folder.
std::string savedInLine(std::string_view folder);
/// From this list, the line takes everything but the names of those that have come.
std::string toBringLine(const FolderNote::Unfinished& list);
std::string broughtLine(const NewName& name, const Checksum& content);
/// All of this is known. It does not end the list.
std::string knownLine(const NotedFolder& from, const std::set<Checksum>& contents);
std::string knownThroughLine(const FolderNote::KnownThrough& known);
/// Nothing from there is missing any more.
std::string finishedLine(const NotedFolder& from);
/// Nothing from there is wanted any more.
std::string refusedLine(const FolderNote::Refused& refused);
/// This does not end the list.
std::string refusedThroughLine(const FolderNote::Refused& refused);

void addLines(FolderNote& note, std::string_view lines);
FolderNote folderNoteFromText(std::string_view text);

std::filesystem::path noteIn(const std::filesystem::path& home);
/// A folder without a note has an empty one. If the note cannot be read, do nothing that depends on it.
DiskResult readFolderNote(Disk& disk, const std::filesystem::path& home, FolderNote& note);
DiskResult addToFolderNote(Disk& disk, const std::filesystem::path& home, std::string_view lines);

/// In which home folder a file was at one moment. Its path does not say that: another stick can have the same letter a
/// moment later.
struct HomeThen {
    std::string mark;  ///< Empty when it had none yet.
    std::string drive; ///< The number of the drive with the file. Empty when nobody knows.

    friend auto operator<=>(const HomeThen&, const HomeThen&) = default;
};
/// Without a home folder, only the drive counts.
HomeThen homeNow(Disk& disk, const std::filesystem::path& home, const std::filesystem::path& file);
enum class IsSame { yes, no, unknown };
IsSame isStillIn(Disk& disk, const std::filesystem::path& home, const std::filesystem::path& file,
                 const HomeThen& then);

/// Empty when it has none, or when that cannot be read.
std::string markOf(Disk& disk, const std::filesystem::path& home);
/// Gives it a mark if it has none. Empty when that fails.
std::string giveMark(Disk& disk, const std::filesystem::path& home);
/// For a copy of a home folder, which has the mark of the first one. Returns the mark that it has then. This is still
/// the old one when that fails.
std::string giveNewMark(Disk& disk, const std::filesystem::path& home, std::string_view old);
/// A song or a sound has been saved in this folder. False when that could not be noted.
bool noteSavedIn(Disk& disk, const std::filesystem::path& home, std::string_view folder);

} // namespace iconsequence
