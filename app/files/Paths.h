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
    return file == juce::File{} ? std::filesystem::path{} : pathOf(file.getFullPathName().toStdString());
}

inline juce::Time timeOf(std::filesystem::file_time_type time)
{
    // macOS 11 has no std::chrono::clock_cast, so this goes by how long ago it was.
    using std::chrono::milliseconds;
    const auto age = std::filesystem::file_time_type::clock::now() - time;
    return juce::Time::getCurrentTime() -
           juce::RelativeTime::milliseconds(std::chrono::duration_cast<milliseconds>(age).count());
}

} // namespace iconsequence
