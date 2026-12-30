#pragma once

#include "core/model/StepLength.h"
#include "core/model/Values.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// A wave goes from loud to quiet and back. It takes this long.
using TremoloSteps = StepLength;

/// Waves in ten seconds, so 50 is 5 Hz.
using TremoloSpeed = Bounded<struct TremoloSpeedTag, 5, 200>;

/// In percent of the sound that goes away between the waves. At 100 there is silence.
using TremoloDepth = Bounded<struct TremoloDepthTag, 0, 100>;

/// At 0 the wave is round. At 100 it is loud for half of the time and quiet for the other half.
using TremoloShape = Bounded<struct TremoloShapeTag, 0, 100>;

/// How much later the right side comes. At 0 both sides move together. At 100 one is loud when the other is quiet.
using TremoloStereo = Bounded<struct TremoloStereoTag, 0, 100>;

/// Makes whole tracks louder and quieter in an even wave. With Sync it follows the song, and a sound on the first step
/// of a wave is loud from its beginning. While the song stands still, the wave goes on for whoever plays the keys.
struct Tremolo {
    bool sync = true; ///< Which of the next two counts. The other one is kept for later.
    TremoloSteps steps{2};
    TremoloSpeed speed{50};
    TremoloDepth depth{60};
    TremoloShape shape{0};
    TremoloStereo stereo{30};
    bool isOn = true;
    EffectMix mix{100};

    friend bool operator==(const Tremolo&, const Tremolo&) = default;
};

} // namespace iconsequence
