#pragma once

// How big the window may get, and where it opens. All sizes are those of the page in it, and always have its shape.
namespace iconsequence::windowSize {

// `screen` is the room that the system leaves free, without the taskbar or the Dock. `frame` is what the title bar and
// the edges of the window take around the page.

// 960 x 600. A screen without the room for that gets what fits, so that nothing is ever cut off.
juce::Point<int> smallest(juce::Rectangle<int> screen, juce::BorderSize<int> frame);

// The same for an open window with a page of this size. When it is smaller already, because it opened on a very small
// screen, it may stay like that on a larger one. Otherwise it would jump as soon as somebody pulls an edge.
juce::Point<int> smallest(juce::Rectangle<int> screen, juce::BorderSize<int> frame, juce::Rectangle<int> page);

juce::Point<int> largest();

// Life size with some room around the window, or what fits. The whole window is on the screen.
juce::Rectangle<int> atStart(juce::Rectangle<int> screen, juce::BorderSize<int> frame);

} // namespace iconsequence::windowSize
