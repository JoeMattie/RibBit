#pragma once

#include "EffectSettings.h"

namespace iconsequence::mixer {

// The pedal of an effect has a name of its own, such as Shark Bite. Whoever reads it should also learn what it is, so it
// always stands together with the kind.

// Such as "Shark Bite (Compressor)", or only the kind while its pedal has no name.
juce::String bothNamesOf(const EffectKind&);

// A tooltip with a header, such as "MASTER 1 - Lily Echo (Delay)". Without a kind, it is "MASTER 1 - empty".
juce::String tooltipAt(int place, const EffectKind*, const juce::String& text);

// For whatever leads from an effect to its settings, and from an empty place to the list of effects.
juce::String tooltipOfLink(int place, const Effect&);

} // namespace iconsequence::mixer
