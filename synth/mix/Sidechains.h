#pragma once

#include "core/model/Pattern.h"
#include "synth/mix/SidechainNotes.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// The stereo sound of one track that something listens to, before its fader, MUTE, SOLO and effects. 1 is the top of
/// its meter with the fader at 100%. The last frames are those of this block, and the ones before them are for a sound
/// that is late. Empty for a track that nothing listens to.
struct SidechainSound {
    std::span<const float> left;
    std::span<const float> right;

    bool empty() const { return left.empty(); }
};

using SidechainSounds = std::array<SidechainSound, trackCount>;

/// What the effects with a Sidechain go by in one place: a compressor, a gate and Follow of a filter by the sound of
/// their track, and a pumper by the notes of it.
struct Sidechains {
    SidechainSounds sounds;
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

    /// The stereo sound of this track for each frame of the block here. Empty when nothing listens to it.
    SidechainSound soundOf(std::size_t track, std::size_t frames) const
    {
        const SidechainSound all = sounds[track];
        if (all.empty())
            return {};
        const std::size_t skip = static_cast<std::size_t>(framesLate) + frames;
        return {all.left.last(skip).first(frames), all.right.last(skip).first(frames)};
    }
};

} // namespace iconsequence
