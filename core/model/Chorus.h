#pragma once

#include "core/model/StepLength.h"
#include "core/support/Bounded.h"

#include <optional>

namespace iconsequence {

/// One sweep round in steps when Sync is on, from a quarter of a step to 32 steps.
using ChorusSteps = StepLengthOf<stepLengthsUpTo32>;

/// Cycles in a hundred seconds, so 60 is 0.6 Hz and 1000 is 10.0 Hz.
using ChorusSpeed = Bounded<struct ChorusSpeedTag, 5, 1000>;

/// Modulation sweep depth, in percent.
using ChorusDepth = Bounded<struct ChorusDepthTag, 0, 100>;

/// Number of phase-spread modulated delay voices, from 1 to 8.
using ChorusVoices = Bounded<struct ChorusVoicesTag, 1, 8>;

/// Stereo phase spread across left and right, in percent. 0 is mono modulation; 100 is full spread.
using ChorusStereo = Bounded<struct ChorusStereoTag, 0, 100>;

/// In hertz. Lows below this stay mono and unmodulated while highs go through the chorus.
using ChorusBass = Bounded<struct ChorusBassTag, 60, 500>;

/// Dry/wet blend, in percent. 100% is pure wet pitch vibrato with no dry signal.
using ChorusMix = Bounded<struct ChorusMixTag, 0, 100>;

/// Multi-voice stereo chorus and vibrato with optional phase-aligned bass split and warm analog-style wet rolloff.
struct Chorus {
    bool sync = false; ///< On, Speed follows steps of the song; off, Speed is in hertz.
    ChorusSteps steps{16};
    ChorusSpeed speed{60};
    ChorusDepth depth{45};
    ChorusVoices voices{3};
    ChorusStereo stereo{75};
    std::optional<ChorusBass> cleanBass{}; ///< Empty when off.
    bool warm = false;                     ///< Gentle high-cut rolloff and subtle warmth on wet voices only.
    ChorusMix mix{50};
    bool isOn = true;

    friend bool operator==(const Chorus&, const Chorus&) = default;
};

} // namespace iconsequence
