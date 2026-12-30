#pragma once

#include "core/model/StepLength.h"
#include "core/model/Values.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// In percent.
using DistortionGain = Bounded<struct DistortionGainTag, 0, 100>;
using DistortionBass = Bounded<struct DistortionBassTag, 0, 100>;
using DistortionTreble = Bounded<struct DistortionTrebleTag, 0, 100>;
using DistortionScoop = Bounded<struct DistortionScoopTag, -100, 100>;
using DistortionMagic = Bounded<struct DistortionMagicTag, 0, 100>;

/// In hertz.
using DistortionSweetSpot = Bounded<struct DistortionSweetSpotTag, 150, 4000>;

/// In halves of a decibel.
using DistortionVolume = Bounded<struct DistortionVolumeTag, -24, 48>;

/// One glide or bounce reference round in steps, as in Tremolo.
using DistortionSteps = StepLength;

/// Cycles in ten seconds, so 10 is 1.0 Hz and 200 is 20.0 Hz.
using DistortionSpeed = Bounded<struct DistortionSpeedTag, 1, 200>;

/// Hard-edge rock and metal distortion inside a split phaser feedback loop. At Gain 0% it acts as a clean phaser.
/// Each track goes through by itself.
struct Distortion {
    /// How the phaser notches move around Sweet spot.
    enum class Ball {
        roll,  ///< Glides up and down evenly, a classic phaser.
        shoot  ///< Each new note launches the ball, bouncing faster and smaller until resting at Sweet spot.
    };

    DistortionGain gain{60};            ///< At 0, the distortion core is clean (clean phaser when Magic > 0).
    DistortionBass bass{50};            ///< Low shelf, flat at 50%.
    DistortionTreble treble{50};        ///< High shelf, flat at 50%.
    DistortionScoop scoop{0};           ///< Above 0 cuts mids at Sweet spot; below 0 lifts them.
    DistortionSweetSpot sweetSpot{525}; ///< Centre frequency of Scoop and resting frequency of the phaser notch.
    DistortionVolume volume{0};         ///< Output loudness, in halves of a decibel.
    DistortionMagic magic{0};           ///< At 0, Piece 1 distortion alone. Higher deepens notches and loop feedback.
    Ball ball = Ball::roll;
    bool sync = true;                   ///< On, Speed follows steps of the song; off, Speed is in hertz.
    DistortionSteps steps{4};
    DistortionSpeed speed{10};
    bool isOn = true;
    EffectMix mix{100};

    friend bool operator==(const Distortion&, const Distortion&) = default;
};

} // namespace iconsequence
