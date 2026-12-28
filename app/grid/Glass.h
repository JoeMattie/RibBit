#pragma once

#include "RaisedKey.h"

namespace iconsequence::grid {

// How strong the light on a glass top is, from 0 to 1. The place goes from 0 to 1 across the top and down it.
float glossAt(juce::Point<float> place);

// Puts a glass top on the face of a key: only white light, so it fits every colour.
void drawGlass(juce::Graphics&, const RaisedKey&, const Pixels&);

} // namespace iconsequence::grid
