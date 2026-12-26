#pragma once

#include "synth/instruments/Waveforms.h"

namespace iconsequence {

// A small drawing of one cycle of a waveform, made from the same wave that is heard. A new waveform in the
// synth therefore gets its picture by itself. Only the wave Pulse looks at the width, in percent.
juce::Path waveShape(Waveform, double pulseWidth, juce::Rectangle<float> area);

} // namespace iconsequence
