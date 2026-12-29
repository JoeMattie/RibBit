#pragma once

#include "songfile/format/FileKind.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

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

/// Where a name stands in a list that goes by name. "bus" is beside "Bus", and "Set 2" comes before "Set 10".
///
/// Make it once for each name of a list. The system gives the name a key, in a language that is always the same, and
/// only keys are compared. So the names always have one order. The comparison of two names that a Mac offers has none:
/// three names can go in a circle, and sorting them can end the program.
///
/// Make and compare those of one list on the same thread. On a Mac, each thread has its own maker of keys, and Apple
/// promises an order only for keys of the same one.
class NamePlace {
public:
    explicit NamePlace(std::string_view itsName) : key(keyOf(itsName)), name(itsName) {}

    bool isBefore(const NamePlace& other) const;

private:
#ifdef __APPLE__
    using Key = std::vector<std::uint32_t>;
#else
    using Key = std::string;
#endif

    /// Nothing for a name that is no text, or when the system gives no key.
    static std::optional<Key> keyOf(std::string_view name);
    /// Below zero when the first one comes first, and above when the second one does.
    static int compare(const Key& one, const Key& other);

    std::optional<Key> key;
    std::string name;
};

/// Whether a file with this name should be one of these.
bool isNamedLike(const FileKind& kind, std::string_view fileName);
/// A song, a sound or a preset for an effect.
bool isNamedLikeOurs(std::string_view fileName);

/// The text with small letters for A to Z.
std::string withSmallLetters(std::string_view text);

/// Whether a drive can take the two names for one: capitals and other ways to write the same letters do not matter, in
/// every language. Two ASCII names only lose their capitals, as with withSmallLetters().
bool isSameFileName(std::string_view one, std::string_view other);

/// For a name that no other file has.
std::string randomLetters();

} // namespace iconsequence
