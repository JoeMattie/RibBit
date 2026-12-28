#pragma once

#include "core/model/Values.h"

namespace iconsequence {

/// In milliseconds, until a reverb is 60 dB quieter. By then it is hardly heard any more.
using ReverbLength = Bounded<struct ReverbLengthTag, 200, 5000>;

/// In milliseconds, between a sound and the start of its reverb.
using ReverbGap = Bounded<struct ReverbGapTag, 0, 250>;

/// In hertz. An effect makes the sound below this quieter.
using LowCut = Bounded<struct LowCutTag, 20, 1000>;

/// The sound of a room. A longer one is also a larger one.
struct Reverb {
    ReverbLength length{1800};
    ReverbGap gap{10};
    LowCut lowCut{200};
    HighCut highCut{6000};
    Volume volume{70};
    bool isOn = true;

    friend bool operator==(const Reverb&, const Reverb&) = default;
};

} // namespace iconsequence
