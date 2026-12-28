#pragma once

#include "RaisedKey.h"

namespace iconsequence::grid {

// Makes metal of a key that has the colours of its body and its face already. This is only light and shadow, so it fits
// every colour.
void drawMetal(juce::Graphics&, const RaisedKey&, const Pixels&);

} // namespace iconsequence::grid
