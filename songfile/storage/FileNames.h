#pragma once

#include "songfile/format/FileKind.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace iconsequence {

/// A file name made from a title, without an ending. It works on every system, whatever the title is. This is "File
/// names" in docs/spec/saving-and-export.md.
std::string fileNameFor(std::string_view title, std::string_view fallback = "Untitled");

/// Why nobody can give this name to a new file or folder. The rules of Windows count on every system, because songs go
/// from one to the other.
enum class NameProblem {
    empty,         ///< Or it is only spaces.
    forbiddenSign, ///< Such as a colon. On Windows, "Bus:2" would be something hidden inside a file called "Bus".
    badEnd,        ///< A point or a space. Windows leaves it out, so the file would have another name.
    reserved,      ///< For a device, such as "NUL" or "com1.old". Whatever is written there is lost.
    hiddenOnMac,   ///< It begins like the files that a Mac hides.
    tooLong
};

/// For a name that a person types, without its ending. Nothing when it is good. Then fileNameFor() leaves it as it is.
std::optional<NameProblem> problemWithName(std::string_view name);

/// The longest path that every program on this system can open: letters on Windows, where an emoji counts as two, and
/// bytes on a Mac. On Windows, this app can also open longer ones.
#ifdef _WIN32
inline constexpr std::size_t longestPath = 259;
#else
inline constexpr std::size_t longestPath = 1'023;
#endif
bool isPathTooLong(const std::filesystem::path& path);

/// The order of Explorer and Finder: "bus" is beside "Bus", and "Set 2" comes before "Set 10".
bool isNameBefore(std::string_view one, std::string_view other);

/// The system's order of two valid UTF-8 names, ignoring capitals and accents and comparing numbers.
int compareNamesForOrder(std::string_view one, std::string_view other);

/// Whether a file with this name should be one of these.
bool isNamedLike(const FileKind& kind, std::string_view fileName);

/// The text with small letters for A to Z.
std::string withSmallLetters(std::string_view text);

/// For a name that no other file has.
std::string randomLetters();

} // namespace iconsequence
