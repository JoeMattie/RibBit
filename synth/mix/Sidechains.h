#pragma once

#include "core/model/Pattern.h"
#include "synth/mix/SidechainNotes.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// How loud each track is that something listens to, frame by frame and on its louder side. That is before its fader,
/// MUTE, SOLO and effects. 1 is the top of its meter with the fader at 100%. The last frames are those of this block,
/// and the ones before them are for a sound that is late. Empty for a track that nothing listens to.
using SidechainLevels = std::array<std::span<const float>, trackCount>;

/// What the effects with a Sidechain go by in one place: a compressor, a gate and Follow of a filter by how loud their
/// track is, and a pumper by the notes of it.
struct Sidechains {
    SidechainLevels levels;
    SidechainNotes notes{};
    /// So many samples later than the tracks the sound comes into this place, because something before it is late. What
    /// an effect goes by has to wait as long, or a dip would come before its kick.
    int framesLate = 0;

    /// For a place that the sound reaches so much later than this one.
    Sidechains later(int frames) const
    {
        Sidechains there = *this;
        there.framesLate += frames;
        return there;
    }

    /// How loud this track is for each frame of the block here. Empty when nothing listens to it.
    std::span<const float> levelsOf(std::size_t track, std::size_t frames) const
    {
        const std::span<const float> all = levels[track];
        return all.empty() ? all : all.last(static_cast<std::size_t>(framesLate) + frames).first(frames);
    }
};

} // namespace iconsequence
