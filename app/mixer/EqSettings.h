#pragma once

#include "EffectSettings.h"

namespace iconsequence::mixer {

// What a person can set about one band of an EQ.
struct EqBandSettings {
    EffectKind types; // Buttons. The bands in the middle have none.
    EffectKind amounts;
};

const std::array<EqBandSettings, Eq::bandCount>& eqBandSettings();

// The gains alone, for a pedal with a slider for each band. They change the same as Gain above.
std::vector<EffectRow> eqGainRows();

// So many steps of the box for Q further up, or down below 0.
EqQ narrower(EqQ, int steps);

juce::String nameOf(EqBand::Type);
juce::String hertzText(int hertz); // Such as "80 Hz" and "3.15 kHz"
int asInText(int hertz);           // The nearest one that hertzText() says exactly.
juce::String gainText(EqGain);     // Such as "+3.5 dB"

} // namespace iconsequence::mixer
