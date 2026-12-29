#pragma once

#include "app.h"
#include "grid/GridPicture.h"

namespace iconsequence::test {

// The grid as it looks in a window this much larger than the page.
juce::Image drawGrid(const grid::GridPicture&, float scale = 1.0f);

// The same with the tails of the notes, for the song with every sound.
grid::GridPicture withTails(grid::GridPicture);

// Draws only what changed over an older image, as a window does.
void redrawChanges(juce::Image&, const grid::GridPicture& before, const grid::GridPicture& after, float scale = 1.0f);

// Draws only these pixels of an image again.
void redraw(juce::Image&, const grid::GridPicture&, const juce::RectangleList<int>& pixels, float scale = 1.0f);

// The largest difference in any colour channel of any pixel, from 0 to 255.
int largestDifference(const juce::Image&, const juce::Image&);

// The image when only half of it is left over the panel behind the grid, as on a silent track.
juce::Image atHalfStrength(const juce::Image&);

// Whether a colour became another one because some of the tint lies over it, and nothing else.
bool isTinted(juce::Colour before, juce::Colour after, juce::Colour tint);

// The images below each other, to see one step after the other.
juce::Image stacked(const std::vector<juce::Image>&);

// Saves an image for people to look at, when ICONSEQUENCE_PICTURES names a folder.
void keepToLookAt(const juce::Image&, const juce::String& name);

} // namespace iconsequence::test
