#pragma once

#include "synth/voices/NoteLoudness.h"

namespace iconsequence {

// How the display draws the loudness of one note, from the moment it begins to the end of its Release.
struct EnvelopeShape {
    std::vector<float> heights; // From left to right, from 0 to 1.
    double letGo = 0;           // In milliseconds, as is the next one.
    double whole = 0;

    // Places are from 0 to 1.
    double placeOfLetGo() const { return letGo / whole; }
    float heightAt(float place) const;

    bool operator==(const EnvelopeShape&) const = default;
};

// A key is held as long as Length says. Without a Length it is held a little longer than it takes to get to Sustain, so
// that all parts of the envelope can be seen, however long they are.
EnvelopeShape envelopeShape(const InstrumentSound&, double msPerStep, int points);

} // namespace iconsequence
