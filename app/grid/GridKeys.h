#pragma once

#include "../controls/Workspace.h"

namespace iconsequence::grid {

// Does what an editing key asks for. Returns false for every other key.
//   Left, right          the same as the STEP buttons
//   Up, down             the track above or below
//   Delete, Backspace    clear
//   Ctrl or Cmd with     X cut, C copy, V paste, A select all, Z undo, Y or Shift+Z redo
bool handleKey(const juce::KeyPress&, Workspace&);

// The arrows that go to another step. Its notes sound for as long as one of them is held.
bool isStepKey(const juce::KeyPress&);
bool isStepKeyDown();

} // namespace iconsequence::grid
