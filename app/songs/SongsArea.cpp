#include "SongsArea.h"

namespace iconsequence {

SongsArea::SongsArea(AppContext&)
{
    setTitle("Songs");
}

void SongsArea::paint(juce::Graphics& g)
{
    look::drawPlaceholder(g, getLocalBounds(), "Songs", "Coming later");
}

} // namespace iconsequence
