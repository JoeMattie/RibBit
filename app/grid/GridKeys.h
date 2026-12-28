#pragma once

#include "../controls/Workspace.h"

namespace iconsequence::grid {

// Does what an editing key asks for. Returns false for every other key. While something covers the grid, only undo and
// redo do anything.
//   Left, right          the same as the STEP buttons
//   Up, down             the track above or below
//   Shift with an arrow  see directionToCarry()
//   Delete               clear
//   Backspace            erase to the left of the selection
//   Ctrl or Cmd with     X cut, C copy, V paste, A select all, Z undo, Y or Shift+Z redo
// While the cursor follows a recording, only up, down, paste, undo and redo do something.
bool handleKey(const juce::KeyPress&, Workspace&);
// Whether it would do something with this key.
bool isShortcut(const juce::KeyPress&);
// Where an arrow points. None for any other key, or with Shift, Ctrl, Alt or Cmd.
// While Select waits, the arrows move its second corner instead of the cursor. While Clone waits, they place its copy.
std::optional<SlotDistance> directionOfArrow(const juce::KeyPress&);
// The same for an arrow with Shift alone, which moves what is selected.
std::optional<SlotDistance> directionToCarry(const juce::KeyPress&);

} // namespace iconsequence::grid
