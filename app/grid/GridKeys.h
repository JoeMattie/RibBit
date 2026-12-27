#pragma once

#include "../controls/Workspace.h"

namespace iconsequence::grid {

// Does what an editing key asks for. Returns false for every other key.
//   Left, right          the same as the STEP buttons
//   Up, down             the track above or below
//   Shift with an arrow  see carryDirectionOf()
//   Delete               clear
//   Backspace            erase to the left of the selection
//   Ctrl or Cmd with     X cut, C copy, V paste, A select all, Z undo, Y or Shift+Z redo
bool handleKey(const juce::KeyPress&, Workspace&);
// Whether it would do something with this key.
bool isShortcut(const juce::KeyPress&);
// While Select waits, the arrows move its second corner instead of the cursor.
bool isArrow(const juce::KeyPress&);
// Where an arrow with Shift moves what is selected, or nothing for any other key.
std::optional<SlotDistance> carryDirectionOf(const juce::KeyPress&);

} // namespace iconsequence::grid
