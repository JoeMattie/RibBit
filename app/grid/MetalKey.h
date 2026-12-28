#pragma once

#include "RaisedKey.h"

namespace iconsequence::grid {

// Makes metal of a key that has the colours of its body and its face already. This is only light and shadow, so it fits
// every colour. The lights along it show these pitches, in semitones: see look::Lights.
void drawMetal(juce::Graphics&, const RaisedKey&, const std::vector<int>& pitches, const Pixels&);

} // namespace iconsequence::grid
