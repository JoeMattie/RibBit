#pragma once

#include "core/model/StepLength.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// In hertz. Carrier frequency when Follow notes is off.
using RingModFrequency = Bounded<struct RingModFrequencyTag, 10, 4000>;

/// In semitones around the tracked note pitch when Follow notes is on.
using RingModTranspose = Bounded<struct RingModTransposeTag, -24, 24>;

/// In percent: 0 = Sine, 33 = Triangle, 67 = Saw, 100 = Square.
using RingModWave = Bounded<struct RingModWaveTag, 0, 100>;

/// In percent of 2 octaves (Wobble LFO depth modulating the carrier frequency).
using RingModWobble = Bounded<struct RingModWobbleTag, 0, 100>;

/// Synced Wobble LFO period, from a quarter of a step up to 32 steps.
using RingModSteps = StepLengthOf<stepLengthsUpTo32>;

/// Wobble LFO cycles in a hundred seconds, so 5 is 0.05 Hz, 200 is 2.00 Hz and 2000 is 20.00 Hz.
using RingModSpeed = Bounded<struct RingModSpeedTag, 5, 2000>;

/// In percent. Links two-way with the row Mix box on 4-track strips and Master without a second blend.
using RingModMix = Bounded<struct RingModMixTag, 0, 100>;

/// Musical ring modulator and single-sideband frequency shifter. Each track goes through by itself.
struct RingMod {
    /// Which sidebands are heard.
    enum class Direction {
        both, ///< Classic ring modulation: sum and difference sidebands.
        up,   ///< Upper sideband frequency shift via analytic Hilbert pair.
        down  ///< Lower sideband frequency shift via analytic Hilbert pair.
    };

    RingModFrequency frequency{220};
    RingModTranspose transpose{0};
    RingModWave wave{0};
    Direction direction = Direction::both;
    RingModWobble wobble{0};
    bool sync = false; ///< On, Speed follows steps of the song; off, Speed is in hertz.
    RingModSteps steps{4};
    RingModSpeed speed{200};
    bool followNotes = false; ///< On, tracks incoming note pitch in Hz and offsets by `transpose`.
    RingModMix mix{50};
    bool isOn = true;

    friend bool operator==(const RingMod&, const RingMod&) = default;
};

} // namespace iconsequence
