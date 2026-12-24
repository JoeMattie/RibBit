#include "ControlsArea.h"

namespace iconsequence
{

ControlsArea::ControlsArea (AppContext&)
{
    setTitle ("Controls");
}

void ControlsArea::paint (juce::Graphics& g)
{
    look::drawPlaceholder (g, getLocalBounds(), "Controls", "Transport, tempo and shuffle, note tools, undo");
}

} // namespace iconsequence
