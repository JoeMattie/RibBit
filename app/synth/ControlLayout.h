#pragma once

#include "synth/instruments/ControlTable.h"

#include <vector>

namespace iconsequence::synthpage {

// The place of one control on the page.
struct ControlPlace {
    const ControlInfo* control;
    juce::Rectangle<int> bounds;
    int choicesInRow = 1; // More than 1 for a control that shows all its choices as buttons.
};

// The controls of one group, under one heading.
struct ControlBlock {
    std::string_view heading;
    juce::Rectangle<int> headingBounds;
    std::vector<ControlPlace> places;
    juce::Rectangle<int> bounds; // Of all of them together.
};

// The controls that the whole sound has once. They stand at the far left, before the choice of the oscillator that all
// others belong to.
inline constexpr std::string_view wholeSoundHeading = "All four";
// This block has no controls of the table. OscillatorChoice goes there.
inline constexpr std::string_view oscillatorHeading = "Oscillator";

// Works out the whole page from the control table, so that a new control needs no new code here.
//
// Controls of one group that follow each other in the table make a block, and blocks stand side by side.
// Controls that show all their choices as buttons, such as the waves and the chords, stand on top of each
// other, where the first of them belongs. Everything is at least as high as a finger needs, if the area allows it.
std::vector<ControlBlock> layOut(const std::vector<const ControlInfo*>& controls, juce::Rectangle<int> area);

// The waves as a list that scrolls up and down, and the display to the right of it, where three of their columns were.
struct WavesAndDisplay {
    juce::Rectangle<int> list; // With the scroll bar at its right edge.
    juce::Rectangle<int> display;
    int wavesInRow = 1;
    int heightOfAllWaves = 0; // More than the list, because some rows are out of view.
};
inline constexpr int scrollBarOfWaves = 8; // How wide it is.
inline constexpr int gapInBlock = 4;       // Also between the waves and their scroll bar.
WavesAndDisplay makeRoomForDisplay(const ControlPlace& waves, int wavesInList);

} // namespace iconsequence::synthpage
