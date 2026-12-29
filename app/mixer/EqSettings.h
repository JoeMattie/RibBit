#pragma once

#include "EffectSettings.h"

namespace iconsequence::mixer {

// What a person can set about one band of an EQ. The bands in the middle are always a bell. Their type counts for
// nothing, and no automation note can hold it.
struct EqBandSettings {
    EffectSetting type, frequency, gain, q;
};

const std::array<EqBandSettings, Eq::bandCount>& eqBandSettings();

// The same for the pedal, with all bands in each row. The names are shorter there.
std::vector<EffectRow> eqRows();

// So many steps of the box for Q further up, or down below 0.
EqQ narrower(EqQ, int steps);

juce::String typeOf(const Eq&, int band); // In words, such as "High pass" and "Bell"
juce::String hertzText(int hertz); // Such as "80 Hz" and "3.15 kHz"
int asInText(int hertz);           // The nearest one that hertzText() says exactly.
juce::String gainText(EqGain);     // Such as "+3.5 dB"

} // namespace iconsequence::mixer
