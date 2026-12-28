#pragma once

#include "PatternGradient.h"

namespace iconsequence::patterns {

// How much the chip of a pattern looks like metal. It does so because of arp notes, and because of the plain notes of
// an instrument with Arp on.
struct PatternMetal {
    float strength = 0;  // From 0 without such notes to 1 with nothing else
    int chordHeight = 0; // How far their pitches are above the notes on average, from 0 to an octave

    friend bool operator==(const PatternMetal&, const PatternMetal&) = default;
};

PatternMetal metalOf(const Pattern&, const SongSounds&);

// From the share of the filled slots that belong to such notes. So a few of them show already: 1 in 10 gives 0.25, 1 in
// 4 gives 0.44, and half of them 0.66. The exponent is the number to tune.
float metalStrengthWith(float share);

} // namespace iconsequence::patterns
