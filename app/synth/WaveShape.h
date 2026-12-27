#pragma once

#include "synth/instruments/Waveforms.h"

namespace iconsequence {

// A wave as the pictures show it.
struct WaveLook {
    Waveform waveform;
    double width = 50; // In percent. Waves that have none are shown without it.
    std::vector<std::int16_t> points = {}; // Only of a drawn wave.

    bool operator==(const WaveLook&) const = default;
};

// A drawing of one cycle of a waveform, made from the same wave that is heard. A new waveform in the synth
// therefore gets its picture by itself.
struct WaveShape {
    juce::Path line;
    float silence = 0; // The height of the line where the wave is 0.
};

WaveShape waveShape(const WaveLook&, juce::Rectangle<float> area);

// The same line without a place of its own. It goes from 0 to 1 to the right and from -1 to 1 upwards, and 0 is silence.
// A drawn wave has as many corners as points.
std::vector<juce::Point<float>> waveCorners(const WaveLook&, int points);

} // namespace iconsequence
