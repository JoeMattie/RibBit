#pragma once

#include "core/model/Song.h"
#include "export/render/RenderedSong.h"
#include "synth/mix/StereoBlock.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

namespace iconsequence::test {

struct Sound {
    std::vector<float> left;
    std::vector<float> right;

    void add(StereoBlock block)
    {
        left.insert(left.end(), block.left.begin(), block.left.end());
        right.insert(right.end(), block.right.begin(), block.right.end());
    }
};

/// An empty folder that is deleted afterwards.
class TemporaryFolder {
public:
    TemporaryFolder()
        : path(std::filesystem::temp_directory_path() / ("iconsequence-test-" + std::to_string(std::random_device{}())))
    {
        std::filesystem::create_directory(path);
    }
    ~TemporaryFolder()
    {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;

    std::ptrdiff_t fileCount() const
    {
        return std::distance(std::filesystem::directory_iterator(path), std::filesystem::directory_iterator{});
    }

    const std::filesystem::path path;
};

inline RenderedSong store(const TemporaryFolder& folder, Sound sound, double sampleRate = 44100)
{
    auto rendered = RenderedSong::create(folder.path, sampleRate);
    REQUIRE(rendered.ok());
    REQUIRE(rendered.value().frames() == 0);
    RenderedSong song = std::move(rendered).value();
    REQUIRE(song.add({sound.left, sound.right}).ok());
    return song;
}

inline Sound playAll(RenderedSong& song)
{
    Sound sound;
    const Status played = song.play([&](StereoBlock block) -> Status {
        sound.add(block);
        return Done{};
    });
    REQUIRE(played.ok());
    return sound;
}

/// Three steps with a note on the first and on the last, so that a sound still rings at the end.
inline Song shortSong()
{
    Song song = songWithFourPatterns();
    song.name = "Short";
    song.patterns[0].at({0, 0}) = Note{};
    slotIn(song, 0, {3, 2}) = Note{.pitch = Pitch{72}};
    song.patterns[0].at({0, 3}) = PatternBreak{};
    return song;
}

} // namespace iconsequence::test
