#pragma once

// Where each area sits. The page is always the same size in page units and is
// scaled to fit the window, so an area can rely on the exact size given here.
namespace iconsequence::layout {

inline constexpr int pageWidth = 1280;
inline constexpr int pageHeight = 800;

struct AreaBounds {
    juce::Rectangle<int> files, songs, grid, controls, buttons, synth, keyboard, soundBar;

    // In the middle of the field under the button grid.
    juce::Rectangle<int> logo;

    // Where the page says that the computer cannot keep up: in the same field, in place of the logo.
    juce::Rectangle<int> overload;

    // Where a large panel opens: over everything below the controls.
    juce::Rectangle<int> largePanel;

    // Where a window opens: over everything below the top row.
    juce::Rectangle<int> window;
};

AreaBounds areaBounds();

} // namespace iconsequence::layout
