#pragma once

#include "PatternGradient.h"

namespace iconsequence::patterns {

// How much the chip of a pattern looks like clear glass. It does so because of its automation notes. Glass has no
// colour of its own: the colours of the notes show through it, and in a pattern without notes the empty place behind it
// does.
struct PatternGlass {
    int automationNotes = 0; // At most glass::fullWith, because more look the same.
    bool isAlone = false;    // In a pattern without notes

    bool isThere() const { return automationNotes > 0; }
    float amount() const; // From 0 with one automation note to 1 with many
    float share() const;  // How much of the chip is glass. The rest is the chip as it is without automation notes.

    friend bool operator==(const PatternGlass&, const PatternGlass&) = default;
};

// From the number of automation notes, whatever they change.
PatternGlass glassWith(int automationNotes, bool hasNotes);
PatternGlass glassOf(const Pattern&, const ColouredPattern&);

} // namespace iconsequence::patterns
