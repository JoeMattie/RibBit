#pragma once

#include "core/model/Values.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// In percent.
using DistortionGain = Bounded<struct DistortionGainTag, 0, 100>;
using DistortionBass = Bounded<struct DistortionBassTag, 0, 100>;
using DistortionTreble = Bounded<struct DistortionTrebleTag, 0, 100>;
using DistortionScoop = Bounded<struct DistortionScoopTag, -100, 100>;

/// In hertz.
using DistortionSweetSpot = Bounded<struct DistortionSweetSpotTag, 150, 4000>;

/// In halves of a decibel.
using DistortionVolume = Bounded<struct DistortionVolumeTag, -24, 48>;

/// Hard-edge rock and metal distortion with sweepable mid scoop. Each track goes through by itself.
struct Distortion {
    DistortionGain gain{60};            ///< At 0, the sound stays clean. At 100, a wall of dirt.
    DistortionBass bass{50};            ///< Low shelf, flat at 50%.
    DistortionTreble treble{50};        ///< High shelf, flat at 50%.
    DistortionScoop scoop{0};           ///< Above 0 cuts mids at Sweet spot; below 0 lifts them.
    DistortionSweetSpot sweetSpot{525}; ///< Centre frequency of Scoop, in hertz.
    DistortionVolume volume{0};         ///< Output loudness, in halves of a decibel.
    bool isOn = true;
    EffectMix mix{100};

    friend bool operator==(const Distortion&, const Distortion&) = default;
};

} // namespace iconsequence
