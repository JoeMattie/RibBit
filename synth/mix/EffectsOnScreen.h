#pragma once

#include "synth/mix/WatchedCompressor.h"
#include "synth/mix/WatchedPlaces.h"
#include "synth/mix/WatchedRounds.h"
#include "synth/mix/WatchedSends.h"
#include "synth/mix/WatchedSound.h"

namespace iconsequence {

/// What the pictures of effects want to know. Null for each that nobody looks at.
struct EffectsOnScreen {
    WatchedSounds* sounds = nullptr;
    WatchedPlaces* compressors = nullptr;
    WatchedCompressor* compressor = nullptr;
    WatchedPlaces* reverbs = nullptr; ///< And amps.
    WatchedPlaces* gates = nullptr;
    WatchedPlaces* loudnessIn = nullptr;
    WatchedPlaces* cutoffs = nullptr;
    WatchedPlaces* flangerSweeps = nullptr;
    WatchedDelays* delays = nullptr;
    WatchedSends* sends = nullptr;
    WatchedRounds* rounds = nullptr; ///< Also while nobody looks, see roundToShow().
    WatchedEqs* eqs = nullptr;
    WatchedLufs* lufs = nullptr;
    WatchedBumperHits* bumperHits = nullptr;
    WatchedTremoloSteps* tremoloSteps = nullptr;
};

} // namespace iconsequence
