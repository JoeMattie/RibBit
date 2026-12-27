#pragma once

#include "synth/instruments/Waveforms.h"

namespace iconsequence {

// A drawing of one cycle of a waveform, made from the same wave that is heard. A new waveform in the synth
// therefore gets its picture by itself.
struct WaveShape {
    juce::Path line;
    float silence = 0; // The height of the line where the wave is 0.
};

// The width is in percent. Waves that have none are drawn without it.
WaveShape waveShape(Waveform, double width, juce::Rectangle<float> area);

} // namespace iconsequence
