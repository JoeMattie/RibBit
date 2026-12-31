#pragma once

#include "SideCommands.h"

namespace iconsequence {

/// Says which instruments of the notes that were just pasted here have no sound in this song. Nothing when all of them
/// have one, and nothing about automation notes.
juce::String silentAfterPaste(const Song&, const Column&, SlotPosition topLeft, const SideBlock& pasted,
                              PasteOptions options);

} // namespace iconsequence
