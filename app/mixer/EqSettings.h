#pragma once

#include "EffectSettings.h"

namespace iconsequence::mixer {

// What a person can set about one band of an EQ.
struct EqBandSettings {
    EffectKind types; // Buttons. The bands in the middle have none.
    EffectKind amounts;
};

const std::array<EqBandSettings, Eq::bandCount>& eqBandSettings();

juce::String nameOf(EqBand::Type);
juce::String hertzText(int hertz); // Such as "80 Hz" and "3.15 kHz"
juce::String gainText(EqGain);     // Such as "+3.5 dB"

} // namespace iconsequence::mixer
