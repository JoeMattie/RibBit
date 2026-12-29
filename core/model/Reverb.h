#pragma once

#include "core/model/Values.h"

namespace iconsequence {

/// In milliseconds, until a reverb is 60 dB quieter. By then it is hardly heard any more.
using ReverbLength = Bounded<struct ReverbLengthTag, 200, 5000>;

/// In milliseconds, between a sound and the start of its reverb.
using ReverbGap = Bounded<struct ReverbGapTag, 0, 250>;

/// The same in tenths of a step, so that it follows the tempo.
using ReverbGapSteps = Bounded<struct ReverbGapStepsTag, 1, 20>;

/// In hertz. An effect makes the sound below this quieter.
using LowCut = Bounded<struct LowCutTag, 20, 1000>;

/// In percent. So much of the sound comes back into the reverb an octave higher, again and again.
using ShimmerAmount = Bounded<struct ShimmerAmountTag, 0, 100>;

/// The sound of a room. A longer one is also a larger one.
struct Reverb {
    ReverbLength length{1800};
    bool gapSync = false; ///< Which of the next two counts. The other one is kept for later.
    ReverbGap gap{10};
    ReverbGapSteps gapSteps{5};
    LowCut lowCut{200};
    HighCut highCut{6300};
    Volume volume{70};
    DuckAmount duck{0};
    ShimmerAmount shimmer{0};
    bool isOn = true;
    /// Holds what sounds in it at this moment, and takes nothing new in. Only a hand or an automation note does that,
    /// while the song plays. The song itself always has it off, and no file holds it. See LiveEngine::setFreeze().
    bool isFrozen = false;

    friend bool operator==(const Reverb&, const Reverb&) = default;
};

} // namespace iconsequence
