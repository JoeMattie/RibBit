#pragma once

#include "synth/engine/LiveEngine.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

// For tests with two songs in one engine. What they expect comes from engines with one song.
namespace iconsequence::twosongs {

inline constexpr double sampleRate = 48000;
inline constexpr int blockFrames = 480;
inline constexpr int blocksInStep = 13; // A little more than one step at 120 beats per minute.

/// Two columns with notes on every track of the first one, and with echoes. A quiet song leaves the limiter nothing to
/// do.
inline Song songWithNotes(int lowestPitch, Volume volume = Volume{10})
{
    Song song = songWithFourPatterns();
    song.order.push_back(Column::with(patternWithNumber(0)));
    song.masterVolume = volume;
    song.instruments[0].controls["release"] = 200.0;
    for (int track = 0; track < trackCount; ++track) {
        song.tracks[static_cast<std::size_t>(track)].sends[0] = Volume{track * 5};
        for (int step = track % 3; step < stepCount; step += 3)
            slotIn(song, 0, {track, step}) = Note{.pitch = Pitch{lowestPitch + track * 2}};
    }
    return song;
}

inline std::shared_ptr<const Song> shared(Song song)
{
    return std::make_shared<const Song>(std::move(song));
}

struct Sound {
    std::vector<float> left, right;

    void hear(LiveEngine& engine, int blocks = 1, int frames = blockFrames)
    {
        hearFrames(engine, blocks * frames, frames);
    }

    /// In blocks of this length and a shorter one at the end.
    void hearFrames(LiveEngine& engine, int frames, int framesInBlock = blockFrames)
    {
        for (int made = 0; made < frames;) {
            const int count = std::min(framesInBlock, frames - made);
            const std::size_t before = left.size();
            left.resize(before + static_cast<std::size_t>(count));
            right.resize(left.size());
            engine.process(left.data() + before, right.data() + before, count);
            made += count;
        }
    }

    float loudest() const { return std::max(loudestSample(left), loudestSample(right)); }
    friend bool operator==(const Sound&, const Sound&) = default;
};

inline Sound sumOf(const Sound& one, const Sound& other)
{
    Sound sum = one;
    for (std::size_t frame = 0; frame < sum.left.size(); ++frame) {
        sum.left[frame] += other.left[frame];
        sum.right[frame] += other.right[frame];
    }
    return sum;
}

/// An engine with the first song in view.
struct Rig {
    explicit Rig(const Song& song, double rate = sampleRate)
    {
        engine.prepare(rate, blockFrames);
        engine.setSong(shared(song));
    }

    void openSecond(const Song& song)
    {
        engine.changeSongs();
        engine.setSong(shared(song));
    }

    LiveEngine engine;
    Sound sound;
};

} // namespace iconsequence::twosongs
