#pragma once

namespace iconsequence::card {

// The box in the middle of the page for a question, and for an export while it runs.

inline constexpr int width = 640;
inline constexpr int padding = 24;
inline constexpr int titleHeight = 28;

// Dims the page and draws the box with its title. Returns the room below the title.
juce::Rectangle<int> draw(juce::Graphics&, juce::Rectangle<int> box, const juce::String& title);

} // namespace iconsequence::card
