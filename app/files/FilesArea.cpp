#include "FilesArea.h"

namespace iconsequence {

FilesArea::FilesArea(AppContext&)
{
    setTitle("Files");
}

void FilesArea::paint(juce::Graphics& g)
{
    look::drawPlaceholder(g, getLocalBounds(), "Files", "Coming later");
}

} // namespace iconsequence
