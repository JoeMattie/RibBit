#pragma once

#include "songfile/storage/Disk.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace iconsequence {

/// What a save writes down about itself, so that the next start of the app can tell how it ended. Lines are only
/// ever added to it.
struct SaveNote {
    std::filesystem::path folder;
    std::string name;                 ///< Of the file itself. The other two are next to it.
    std::string temporary;
    std::string backup;
    std::optional<Checksum> replaced; ///< Of the file that the person agreed to replace, if there was one.
    /// The newest recovery copy when the song was copied for this save. Only for Save and Save as.
    std::optional<std::uint64_t> newestCopy;
    std::filesystem::path home;       ///< The home folder around the file, if it has a mark.
    std::string mark;                 ///< Of that one. Later, another stick can have the same letter.
    std::string drive;                ///< Its number. Somebody can copy a whole stick, with the mark.
    std::optional<Checksum> checksum; ///< Of the new file, once it has been read back.
    bool saved = false;

    std::filesystem::path file() const { return folder / pathOf(name); }
    std::filesystem::path temporaryFile() const { return folder / pathOf(temporary); }
    std::filesystem::path backupFile() const { return folder / pathOf(backup); }
};

// Each gives one line.
std::string firstLine(const SaveNote& note);
std::string checkedLine(const Checksum& checksum);
std::string savedLine();
/// After that one, when it turns out to be wrong.
std::string notSavedLine();

/// Reads what was completely written. Nothing comes back when that does not include the first line. Then the save
/// had not touched the folder of its file yet.
std::optional<SaveNote> noteFromText(std::string_view text);

} // namespace iconsequence
