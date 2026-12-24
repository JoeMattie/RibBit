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
};

// Works out the whole page from the control table, so that a new control needs no new code here.
//
// Controls of one group that follow each other in the table make a block, and blocks stand side by side.
// Controls that show all their choices as buttons, such as the waves and the chords, stand on top of each
// other, where the first of them belongs. Everything is at least as high as a finger needs, if the area allows it.
std::vector<ControlBlock> layOut(const std::vector<const ControlInfo*>& controls, juce::Rectangle<int> area);

} // namespace iconsequence::synthpage
