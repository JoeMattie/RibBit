#include "OptionsArea.h"

namespace iconsequence
{

OptionsArea::OptionsArea (AppContext&)
{
    setTitle ("Options");
}

void OptionsArea::paint (juce::Graphics& g)
{
    look::drawPlaceholder (g, getLocalBounds(), "Options", "Small panel of toggles");
}

} // namespace iconsequence
