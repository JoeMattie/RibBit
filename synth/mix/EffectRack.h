#pragma once

#include "core/model/Song.h"
#include "synth/mix/DelayEffect.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/voices/Leftovers.h"

#include <array>
#include <cstddef>
#include <vector>

namespace iconsequence {

/// The rack of effects that all tracks share. Each place gets a share of every track, and only what its effect makes
/// of that comes back. Safe on the sound thread, apart from the constructor.
class EffectRack {
public:
    /// Allocates the memory for every kind of effect in every place. No block may be longer than `mostFrames`.
    EffectRack(double sampleRate, int mostFrames);

    /// Adds what comes back from all places. `heard` is each track after its volume, MUTE and SOLO. `stepFrames` is
    /// the length of a step now, also while the song is stopped.
    void addTo(StereoBlock out, const TrackBlocks& heard, const Song& song, double stepFrames);

    /// Ends what still sounds in here with a short fade.
    void end();

    /// The same, because another song is opened. This end keeps the master volume that it had, and comes from
    /// addEarlierSongTo(). The next block starts with the settings of the new song instead of moving there.
    void leaveSong(float masterGain);
    void addEarlierSongTo(StereoBlock out) { earlierLeftovers.addTo(out); }

    bool isSilent() const;

private:
    struct Place {
        explicit Place(double sampleRate) : delay(sampleRate) {}

        std::array<SmoothGain, trackCount> sends;
        /// For all that comes in. After an end, what sounds at that moment must not come in with a jump.
        SmoothGain entrance;
        Effect effect; ///< None while the one of the song is off.
        DelayEffect delay;
    };

    void follow(Place& place, const Song& song, std::size_t number);
    bool collect(Place& place, const TrackBlocks& heard, StereoBlock in);
    void end(Place& place);

    int fadeFrames;
    int moveFrames;
    bool isFirstBlock = true;
    std::vector<Place> places;
    std::vector<float> incoming; ///< For one place, first the left side and then the right one.
    std::vector<float> ending;
    std::vector<float> silence;
    Leftovers leftovers;
    Leftovers earlierLeftovers;
};

} // namespace iconsequence
