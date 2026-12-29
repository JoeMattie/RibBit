#pragma once

#include "core/model/Pattern.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// In decibels. 0 is the top of the level meter of a track.
using CompressorThreshold = Bounded<struct CompressorThresholdTag, -36, 0>;

/// In halves, so 8 is 4:1. A sound 4 dB over the threshold then comes out 1 dB over it.
using CompressorRatio = Bounded<struct CompressorRatioTag, 2, 40>;

/// In milliseconds.
using CompressorAttack = Bounded<struct CompressorAttackTag, 1, 100>;
using CompressorRelease = Bounded<struct CompressorReleaseTag, 20, 2000>;

/// In halves of a decibel.
using CompressorGain = Bounded<struct CompressorGainTag, 0, 48>;

/// In percent. The rest is the sound as it came in.
using CompressorMix = Bounded<struct CompressorMixTag, 0, 100>;

/// The number of a track, from 1. 0 is Off.
using CompressorSidechain = Bounded<struct CompressorSidechainTag, 0, trackCount>;

/// Makes the loud parts of whole tracks quieter. All tracks that go through it are squashed together, so that a bass
/// makes room for a kick. With a Sidechain, it goes by that track alone, which need not go through or be heard.
struct Compressor {
    CompressorThreshold threshold{-9};
    CompressorRatio ratio{8};
    CompressorAttack attack{10};    ///< How fast it takes hold.
    CompressorRelease release{150}; ///< How fast it lets go.
    CompressorGain gain{0};         ///< Makes up for what was squashed.
    CompressorMix mix{100};
    CompressorSidechain sidechain{0};
    bool isOn = true;

    friend bool operator==(const Compressor&, const Compressor&) = default;
};

} // namespace iconsequence
