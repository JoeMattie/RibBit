#pragma once

#include "EffectSettings.h"

namespace iconsequence::mixer {

// What a person can set about one band of an EQ.
struct EqBandSettings {
    EffectSetting type, frequency, gain, q, slope, shift, threshold;
};

const std::array<EqBandSettings, Eq::bandCount>& eqBandSettings();

// The same for the pedal, with all bands in each row. Some words are shorter there. Slope and Shift share the last row:
// a shelf shows its Shift, and any other type a Slope, which is grey without a pass.
std::vector<EffectRow> eqRows();

// So many steps of the box for Q further up, or down below 0.
EqQ narrower(EqQ, int steps);

juce::String textOf(EqBand::Type); // Such as "High pass"
juce::String hertzText(int hertz);  // Such as "80 Hz" and "3.15 kHz"
int asInText(int hertz);            // The nearest one that hertzText() says exactly.
juce::String gainText(EqGain);      // Such as "+3.5 dB"

} // namespace iconsequence::mixer
