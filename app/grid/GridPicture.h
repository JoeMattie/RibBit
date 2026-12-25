#pragma once

#include "../options/Toggles.h"
#include "GridLayout.h"
#include "RaisedKey.h"
#include "core/model/Pattern.h"

namespace iconsequence::grid {

// Everything the grid shows at one moment. Drawing depends on nothing else.
struct GridPicture {
    Pattern pattern;
    SlotPosition cursor;
    SlotRect selection;
    std::optional<int> playheadStep; // Empty when the playhead is in another pattern, or is the line on top.
    PlayheadStyle playheadStyle = PlayheadStyle::box;

    // Where a block was before a drag that has not been let go yet. The rest of the picture then
    // shows how things will be after letting go.
    std::optional<SlotRect> liftedFrom;
    bool landsAsCopy = false; // Whether the block also stays where it was. A plus sign says so.

    // The box that is being drawn, exactly from where the press began to where it is now.
    std::optional<juce::Rectangle<float>> selectionBox{};

    // The tracks that MUTE or SOLO silences.
    std::array<bool, trackCount> isSilent{};
};

// Outlines may reach this far outside the slots they surround. At the edges of the grid, that is outside the grid.
inline constexpr float outlineReach = 3.0f;

// The areas that look different in the two pictures, so that nothing else has to be drawn again.
juce::RectangleList<int> changedAreas(const GridLayout&, const GridPicture& before, const GridPicture& after);

// Where the plus sign goes: on a corner of the block that will land, and always inside the grid.
juce::Rectangle<float> copySign(const GridLayout&, const SlotRect& landingPlace);

// Draws whatever touches the clip region of the Graphics.
void paintGrid(juce::Graphics&, const GridLayout&, const GridPicture&, const Pixels&);

// The playhead line lies on top of the grid and covers the side of a frame at the same step. This draws the bright part
// of the frames over it again, and leaves the rest of the line in sight beside them.
void paintFramesOverLine(juce::Graphics&, const GridLayout&, const GridPicture&, juce::Rectangle<int> line);

} // namespace iconsequence::grid
