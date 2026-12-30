#pragma once

#include "core/model/Sidechain.h"
#include "core/model/Values.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// In decibels. 0 is the top of the level meter of a track.
using GateThreshold = Bounded<struct GateThresholdTag, -60, 0>;

// In milliseconds.
using GateAttack = Bounded<struct GateAttackTag, 1, 100>;
using GateHold = Bounded<struct GateHoldTag, 10, 1000>; ///< Never shorter, or each wave of a low note could shut it.
using GateRelease = Bounded<struct GateReleaseTag, 10, 2000>;

/// How many decibels a shut door takes away. The highest is Full: nothing is left.
using GateRange = Bounded<struct GateRangeTag, 1, 61>;

/// Lets a track through only while it is loud, so that a sound that dies away is over earlier. Each track has a door of
/// its own, and never opens that of another track. With a Sidechain, there is one door for all that goes through, and
/// only that track opens it.
struct Gate {
    GateThreshold threshold{-18}; ///< The door opens over it, and shuts when the track stays 6 dB below it.
    GateAttack attack{1};         ///< How long the door takes to open.
    GateHold hold{20};            ///< For how long the track has to be quiet until the door shuts.
    GateRelease release{50};      ///< How long the door takes to shut.
    GateRange range{GateRange::highest};
    Sidechain sidechain{0}; ///< It hears that track before its fader, MUTE, SOLO and effects.
    bool isOn = true;
    EffectMix mix{100};

    friend bool operator==(const Gate&, const Gate&) = default;
};

} // namespace iconsequence
