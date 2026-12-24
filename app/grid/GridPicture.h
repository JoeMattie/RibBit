#pragma once

#include "../options/Toggles.h"
#include "GridLayout.h"
#include "core/model/Pattern.h"

namespace iconsequence::grid {

// Everything the grid shows at one moment. Drawing depends on nothing else.
struct GridPicture {
    Pattern pattern;
    SlotPosition cursor;
    SlotRect selection;
    std::optional<int> playheadStep; // Empty when the playhead is in another pattern.
    PlayheadStyle playheadStyle = PlayheadStyle::box;

    // Where a block was before a drag that has not been let go yet. The rest of the picture then
    // shows how things will be after letting go.
    std::optional<SlotRect> liftedFrom;
};

// The areas that look different in the two pictures, so that nothing else has to be drawn again.
juce::RectangleList<int> changedAreas(const GridLayout&, const GridPicture& before, const GridPicture& after);

// Draws whatever touches the clip region of the Graphics.
void paintGrid(juce::Graphics&, const GridLayout&, const GridPicture&);

} // namespace iconsequence::grid
