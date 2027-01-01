#pragma once

// Where each area sits. The page is always the same size in page units and is
// scaled to fit the window, so an area can rely on the exact size given here.
namespace iconsequence::layout {

inline constexpr int pageWidth = 1280;
inline constexpr int pageHeight = 800;
inline constexpr int viewWidth = 165;
inline constexpr int writeWidth = 59;

struct AreaBounds {
    // The shelf stands at the left, beside the synth strip and the keyboard.
    juce::Rectangle<int> files, songs, transport, grid, shelf, controls, synth, keyboard;
    juce::Rectangle<int> writeView, gridViews, footerViews;

    // In the corner of `files`, below the song buttons.
    juce::Rectangle<int> logo;

    // Where the page says that something is wrong with the sound: in place of the song's name.
    juce::Rectangle<int> soundWarning;

    // Where the page says something for a few seconds: over the logo.
    juce::Rectangle<int> message;

    // Where a large panel opens: over the keyboard and playing bank.
    juce::Rectangle<int> largePanel;

    // Where a large panel has its title: over the instrument strip, up to the footer buttons.
    juce::Rectangle<int> panelTitle;

    // Where a panel without a title has a row of its own instead. The view controls stand right of it.
    juce::Rectangle<int> panelRow;

    // Where a window opens: over everything below the top row, with its title at the top of that.
    juce::Rectangle<int> window, windowTitle;
};

AreaBounds areaBounds();

} // namespace iconsequence::layout
