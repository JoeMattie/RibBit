#pragma once

#include "../synth/ToText.h"
#include "songfile/storage/Disk.h"

namespace iconsequence {

// JUCE and the song files name the same places in different ways.

inline juce::File fileOf(const std::filesystem::path& path)
{
    return path.empty() ? juce::File{} : juce::File{toText(textOf(path))};
}

inline std::filesystem::path pathTo(const juce::File& file)
{
    if (file == juce::File{})
        return {};
    // JUCE calls the root of a drive "E:". For Windows, that is the folder there that somebody was in last.
    const auto path = pathOf(file.getFullPathName().toStdString());
    return path.has_root_name() && !path.has_root_directory() ? path / "/" : path;
}

inline juce::Time timeOf(std::filesystem::file_time_type time)
{
    // macOS 11 has no std::chrono::clock_cast, so this goes by how long ago it was.
    using std::chrono::milliseconds;
    const auto age = std::filesystem::file_time_type::clock::now() - time;
    return juce::Time::getCurrentTime() -
           juce::RelativeTime::milliseconds(std::chrono::duration_cast<milliseconds>(age).count());
}

// Whether two paths name the same place, after links are followed. Unknown when the drive cannot say.
enum class SamePlace { no, yes, unknown };

// Many drives do not care about capitals, and some keep an accent as a letter of its own.
inline bool haveSameFileName(const std::filesystem::path& one, const std::filesystem::path& other)
{
    const auto nameOf = [](const std::filesystem::path& path) {
#if JUCE_MAC
        return toText(textOf(path.filename())).convertToPrecomposedUnicode();
#else
        return toText(textOf(path.filename()));
#endif
    };
    return nameOf(one).equalsIgnoreCase(nameOf(other));
}

// Both paths have already had their links followed by the disk.
inline SamePlace samePlaceOfResolved(Disk& disk, const std::filesystem::path& one,
                                     const std::filesystem::path& other)
{
    if (one == other)
        return SamePlace::yes;
    if (!haveSameFileName(one, other))
        return SamePlace::no;
    const auto sameFolder = disk.isSameFile(one.parent_path(), other.parent_path());
    if (!sameFolder)
        return SamePlace::unknown;
    if (!*sameFolder)
        return SamePlace::no;
    const auto sameFile = disk.isSameFile(one, other);
    if (!sameFile)
        return SamePlace::unknown;
    return *sameFile ? SamePlace::yes : SamePlace::no;
}

inline SamePlace samePlace(Disk& disk, const std::filesystem::path& one, const std::filesystem::path& other)
{
    return samePlaceOfResolved(disk, disk.resolved(one), disk.resolved(other));
}

} // namespace iconsequence
