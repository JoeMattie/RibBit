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

// By their names alone. Nothing is inside an empty one.
inline bool liesIn(const juce::File& folder, const juce::File& around)
{
    return around != juce::File{} && (folder == around || folder.isAChildOf(around));
}

inline juce::Time timeOf(std::filesystem::file_time_type time)
{
    // macOS 11 has no std::chrono::clock_cast, so this goes by how long ago it was.
    using std::chrono::milliseconds;
    const auto age = std::filesystem::file_time_type::clock::now() - time;
    return juce::Time::getCurrentTime() -
           juce::RelativeTime::milliseconds(std::chrono::duration_cast<milliseconds>(age).count());
}

// Many drives do not care about capitals, and some keep an accent as a letter of its own.
inline bool haveSameName(const std::filesystem::path& one, const std::filesystem::path& other)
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

enum class LeadsToOpenSong { no, yes, nobodyKnows };

// Whichever way or link it is. A second hard link is another song, because Save replaces only the open one. This looks
// at the disk.
//
// The links in the path of the open song were followed when it was opened or saved. So its own drive, which may not
// answer any more, is asked only about a file with the same name.
inline LeadsToOpenSong leadsToOpenSong(Disk& disk, const std::filesystem::path& file,
                                       const std::filesystem::path& open)
{
    if (open.empty())
        return LeadsToOpenSong::no;
    const auto real = file == open ? open : disk.resolved(file);
    if (real == open)
        return LeadsToOpenSong::yes;
    if (!haveSameName(real, open))
        return LeadsToOpenSong::no;
    const auto isSameFolder = disk.isSameFile(real.parent_path(), open.parent_path());
    if (isSameFolder == false)
        return LeadsToOpenSong::no;
    const auto isSame = isSameFolder ? disk.isSameFile(real, open) : std::nullopt;
    if (!isSame)
        return LeadsToOpenSong::nobodyKnows;
    return *isSame ? LeadsToOpenSong::yes : LeadsToOpenSong::no;
}

} // namespace iconsequence
