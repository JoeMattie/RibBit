#include "SynthArea.h"

namespace iconsequence {

SynthArea::SynthArea(AppContext&)
{
    setTitle("Synth");
}

void SynthArea::paint(juce::Graphics& g)
{
    look::drawPlaceholder(g, getLocalBounds(), "Synth", "Coming later");
}

} // namespace iconsequence
