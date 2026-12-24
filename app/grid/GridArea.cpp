#include "GridArea.h"

namespace iconsequence
{

GridArea::GridArea (AppContext&)
{
    setTitle ("Grid");
}

void GridArea::paint (juce::Graphics& g)
{
    look::drawPlaceholder (g, getLocalBounds(), "Grid", "8 tracks by 32 steps, cursor, selection and playhead");
}

} // namespace iconsequence
