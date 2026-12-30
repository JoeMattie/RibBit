#pragma once

#include "core/model/StepLength.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// One sweep cycle in steps, from 1/4 step up to 64 steps, when Sync is on.
using FlangerSteps = StepLengthOf<stepLengthsUpTo64>;

/// Cycles in a hundred seconds, so 35 is 0.35 Hz and 1000 is 10.00 Hz.
using FlangerSpeed = Bounded<struct FlangerSpeedTag, 5, 1000>;

/// Delay sweep range, in percent.
using FlangerDepth = Bounded<struct FlangerDepthTag, 0, 100>;

/// Manual base delay time in tenths of a millisecond, so 2 is 0.2 ms and 100 is 10.0 ms.
using FlangerDelay = Bounded<struct FlangerDelayTag, 2, 100>;

/// Regenerated comb resonance, in percent. Positive is bright jet resonance; negative inverts phase for a hollow comb.
using FlangerFeedback = Bounded<struct FlangerFeedbackTag, -95, 95>;

/// Phase offset between left and right sweep waves, in percent (0 = mono sweep, 100 = opposite L/R phase).
using FlangerStereo = Bounded<struct FlangerStereoTag, 0, 100>;

/// Dry/wet blend, in percent. Default 50% gives the deepest comb cancellation.
using FlangerMix = Bounded<struct FlangerMixTag, 0, 100>;

/// Classic jet-plane flanger with positive and negative feedback, stereo phase spread, and dual-line through-zero
/// cancellation. Each track goes through by itself.
struct Flanger {
    bool sync = false; ///< On, Speed follows steps of the song; off, Speed is in hertz.
    FlangerSteps steps{16};
    FlangerSpeed speed{35};
    FlangerDepth depth{60};
    FlangerDelay delay{15};
    FlangerFeedback feedback{50};
    FlangerStereo stereo{50};
    FlangerMix mix{50};
    bool throughZero = false; ///< On, delays dry path to match modulated center so the sweep passes through 0 ms.
    bool isOn = true;

    friend bool operator==(const Flanger&, const Flanger&) = default;
};

} // namespace iconsequence
