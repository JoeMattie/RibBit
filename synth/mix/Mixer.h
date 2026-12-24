#pragma once

#include "core/model/Song.h"
#include "synth/mix/TrackBuffers.h"

#include <array>

namespace iconsequence {

/// The loudest sample in a stretch of sound. 1 is full scale.
struct Levels {
    std::array<float, trackCount> tracks{}; ///< After the track's volume.
    float left = 0;
    float right = 0;
};

/// Applies the track volumes and adds the tracks together. Safe on the sound thread.
class Mixer {
public:
    explicit Mixer(double sampleRateToUse) : sampleRate(sampleRateToUse) {}

    /// Replaces what is in `out`. All blocks have the same length.
    Levels mix(const std::array<TrackSettings, trackCount>& settings, const TrackBlocks& tracks, StereoBlock out);

private:
    [[maybe_unused]] double sampleRate;
};

} // namespace iconsequence
