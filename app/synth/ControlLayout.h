#pragma once

#include "synth/instruments/ControlTable.h"

#include <vector>

namespace iconsequence::synthpage {

// All widths of the sections. Every button and every control is equally wide, and the display takes what is left.
inline constexpr int buttonWidth = 58;

// Two pixels for the automation edge and one between it and the keyboard ring.
inline constexpr int focusInsetInNote = 3;
inline constexpr int gapInBlock = 4; // Between two buttons, also from top to bottom.
inline constexpr int gapBetweenBlocks = 10;
inline constexpr int scrollBarOfWaves = 8;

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

// This block has no controls of the table. OscillatorChoice goes there.
inline constexpr std::string_view oscillatorHeading = "Oscillator";

// Works out the whole page from the control table, so that a new control needs no new code here.
//
// Controls of one group that follow each other in the table make a block. The blocks stand side by side, in the order
// that ControlLayout.cpp lists. Controls that show all their choices as buttons, such as the waves and the chords,
// stand on top of each other, where the first of them belongs, and get all the width that the others leave. Everything
// is at least as high as a finger needs, if the area allows it.
std::vector<ControlBlock> layOut(const std::vector<const ControlInfo*>& controls, juce::Rectangle<int> area);

// The number of the section that the control stands in, counted from the left. For lists that go through the controls
// in the same order.
int sectionFromLeft(const ControlInfo&);

// The waves as a list that scrolls up and down, and the display to the right of it.
struct WavesAndDisplay {
    juce::Rectangle<int> list; // With the scroll bar at its right edge.
    juce::Rectangle<int> display;
    int wavesInRow = 1;
    int heightOfAllWaves = 0; // More than the list, because some rows are out of view.
};
WavesAndDisplay makeRoomForDisplay(const ControlPlace& waves, int wavesInList);

} // namespace iconsequence::synthpage
