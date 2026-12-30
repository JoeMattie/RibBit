#pragma once

#include "core/model/Sidechain.h"
#include "core/model/StepLength.h"
#include "core/model/Values.h"
#include "core/support/Bounded.h"

#include <optional>

namespace iconsequence {

/// A round goes from one duck to the next. It takes this long.
using PumperSteps = StepLength;

/// Rounds in ten seconds, so 20 is 2 Hz.
using PumperSpeed = Bounded<struct PumperSpeedTag, 5, 100>;

/// In percent of the sound that goes away. At 100 there is silence.
using PumperDepth = Bounded<struct PumperDepthTag, 0, 100>;

// How long each part of a duck takes, in percent of a round. So the duck keeps its form at any speed.
using PumperAttack = Bounded<struct PumperAttackTag, 0, 50>;    ///< To go down.
using PumperHold = Bounded<struct PumperHoldTag, 0, 50>;        ///< To stay down.
using PumperRelease = Bounded<struct PumperReleaseTag, 0, 100>; ///< To come back.

/// How the sound comes back: at 0 most of it early, at 50 evenly, at 100 most of it late.
using PumperShape = Bounded<struct PumperShapeTag, 0, 100>;

/// Moves the whole duck against the beat, in percent of a round. Below 0 it comes earlier.
using PumperShift = Bounded<struct PumperShiftTag, -50, 50>;

/// In hertz.
using PumperBass = Bounded<struct PumperBassTag, 60, 500>;

/// Ducks whole tracks in time with the song, as if a kick pushed them away. Without a shift, the sound is all the way
/// down exactly when a step begins, so the attack lies before that. When the parts together are longer than a round,
/// the next attack begins where the release has got to, and the sound never comes back all the way.
///
/// With a Sidechain, each note of that track starts one duck instead, and a round only says how long the parts are. The
/// attack begins with the note, or earlier or later by the shift. Between two ducks the sound is whole.
///
/// With Bass only, just what is below that frequency ducks. So a bass makes room for the kick and keeps its bite.
struct Pumper {
    bool sync = true; ///< Which of the next two counts. The other one is kept for later.
    PumperSteps steps{4};
    PumperSpeed speed{20};
    PumperDepth depth{70};
    PumperAttack attack{2};
    PumperHold hold{0};
    PumperRelease release{60};
    PumperShape shape{50};
    PumperShift shift{0};
    Sidechain sidechain{0};
    std::optional<PumperBass> bassOnly{}; ///< Empty when it is off.
    bool isOn = true;
    EffectMix mix{100};

    friend bool operator==(const Pumper&, const Pumper&) = default;
};

} // namespace iconsequence
