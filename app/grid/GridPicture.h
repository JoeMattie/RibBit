#pragma once

#include "../controls/CellSelection.h"
#include "../options/Toggles.h"
#include "GlideLines.h"
#include "GridLayout.h"
#include "NoteTails.h"
#include "RaisedKey.h"
#include "core/model/Column.h"

namespace iconsequence::grid {

// Everything the grid shows at one moment. Drawing depends on nothing else.
struct GridPicture {
    SlotGrid slots;
    std::optional<Automation> back; // With it, the grid shows the back of the patterns, and the slots faintly.
    GlideLines glideLines; // Between the automation notes on the back.
    std::optional<SlotPosition> armed; // The automation note on the back that takes what the person moves.
    SlotPosition cursor;
    SlotRect selection;
    std::optional<CellSelection> cells{}; // Confirmed cells behind an added box, or a selection with gaps.
    look::ColourName selectorColour = &look::Skin::active;
    std::optional<int> playheadStep; // Empty when the playhead is in another pattern, or is the line on top.
    PlayheadStyle playheadStyle = PlayheadStyle::box;

    // Where a block was before a drag that has not been let go yet. The rest of the picture then
    // shows how things will be after letting go.
    std::optional<SlotRect> liftedFrom;
    bool landsAsCopy = false; // Whether the block also stays where it was. Its new place is red then, not white.

    std::optional<SlotRect> strokeFrame{};
    bool isBoxBeingDrawn = false;

    // The tracks that MUTE or SOLO silences.
    std::array<bool, trackCount> isSilent{};

    look::InstrumentColours instrumentColours = look::instrumentColours(Song{}); // The defaults.
    look::InstrumentArps arps;

    std::shared_ptr<const NoteTails> tails = std::make_shared<const NoteTails>(); // Of the notes in slots. Never null.

    // How red the frame of the selection is, from 0 to 1. It is for a moment after something was erased.
    float redness = 0;
};

// Outlines may reach this far outside the slots they surround. At the edges of the grid, that is outside the grid.
inline constexpr float outlineReach = 3.0f;

// Adjacent notes ending at the right edge keep their pitch labels inside their own cells.
int firstPitchKeptInCell(const SlotGrid&, int track);

// The areas that look different in the two pictures, so that nothing else has to be drawn again.
juce::RectangleList<int> changedAreas(const GridLayout&, const GridPicture& before, const GridPicture& after);

// Draws whatever touches the clip region of the Graphics.
void paintGrid(juce::Graphics&, const GridLayout&, const GridPicture&, const Pixels&);

// The playhead line lies on top of the grid and covers the side of a frame at the same step. This draws the bright part
// of the frames over it again, and leaves the rest of the line in sight beside them.
void paintFramesOverLine(juce::Graphics&, const GridLayout&, const GridPicture&, juce::Rectangle<int> line);

} // namespace iconsequence::grid
