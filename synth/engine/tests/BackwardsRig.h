#pragma once

#include "synth/engine/LiveEngine.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// For the tests of the sound that runs backwards.
namespace iconsequence::backwards {

inline constexpr int step = 6000; // At 120 BPM and 48 kHz.
inline constexpr int fade = 1300; // After it, only one of the two sounds of a change is left.
inline constexpr std::size_t room = 20 * 48000;

inline Song songWithNotes(int columns)
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (int column = 0; column < columns; ++column) {
        Pattern pattern{.id = patternWithNumber(column)};
        for (int at = column % 3; at < stepCount; at += 2 + column % 3)
            pattern.at({at % 4, at}) = Note{.pitch = Pitch{40 + (at * 7 + column * 5) % 20}, .velocity = Velocity{60}};
        song.patterns.push_back(pattern);
        song.order.push_back(Column::with(pattern.id));
    }
    for (Instrument& instrument : song.instruments)
        instrument.controls["waveform"] = std::string("sine"); // Any jump of the sound is easy to see then.
    return song;
}

struct Rig {
    explicit Rig(const Song& song, std::optional<std::size_t> framesKept = room)
    {
        if (framesKept)
            engine.keepSound(*framesKept);
        engine.prepare(48000, 480);
        send(song);
    }

    void send(const Song& song) { engine.setSong(std::make_shared<const Song>(song)); }

    void hear(int frames, int framesInBlock = 480)
    {
        for (int done = 0; done < frames; done += framesInBlock) {
            const auto from = static_cast<std::ptrdiff_t>(left.size());
            const int count = std::min(framesInBlock, frames - done);
            left.resize(left.size() + static_cast<std::size_t>(count));
            right.resize(left.size());
            engine.process(&*(left.begin() + from), &*(right.begin() + from), count);
        }
    }

    float loudest(int from, int to) const
    {
        float loudestSoFar = 0;
        for (int frame = from; frame < to; ++frame)
            loudestSoFar = std::max(loudestSoFar, std::abs(at(frame)));
        return loudestSoFar;
    }

    float largestJump(int from, int to) const
    {
        float largest = 0;
        for (int frame = from + 1; frame < to; ++frame)
            largest = std::max(largest, std::abs(at(frame) - at(frame - 1)));
        return largest;
    }

    /// The sound that was made at this frame. It came a little later out of the limiter.
    float at(int frame) const { return left.at(static_cast<std::size_t>(frame + engine.delayFrames())); }
    int frames() const { return static_cast<int>(left.size()) - engine.delayFrames(); }

    LiveEngine engine;
    std::vector<float> left, right;
};

/// Whether the sound from `now` on is that of `other` before `then`, backwards.
inline bool isMirrored(const Rig& rig, int now, const Rig& other, int then, int frames, int first = 0)
{
    for (int frame = first; frame < frames; ++frame)
        if (rig.at(now + frame) != other.at(then - 1 - frame))
            return false;
    return true;
}

inline bool isMirrored(const Rig& rig, int now, int then, int frames, int first = 0)
{
    return isMirrored(rig, now, rig, then, frames, first);
}

} // namespace iconsequence::backwards
