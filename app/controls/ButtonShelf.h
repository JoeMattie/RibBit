#pragma once

#include "../app.h"

namespace iconsequence {

// A heading, and buttons below it in rows that scroll up and down when there are many. The lists of sounds and of
// presets for effects are made of these.
class ButtonShelf final : public juce::Component {
public:
    using Buttons = std::vector<std::unique_ptr<juce::TextButton>>;

    // So that what stands beside it can be in line with its rows.
    static constexpr int headingHeight = 15, rowsInView = 3, gapBetweenButtons = 4;
    // Both lists have their folders at the left, two in a row, and other buttons at the right.
    static constexpr int foldersWidth = 290, gapBetweenShelves = 14, sideWidth = 180;

    ButtonShelf();

    void setWords(const juce::String& heading, const juce::String& wordsWhenEmpty);
    void fill(Buttons);
    const Buttons& all() const { return buttons; }

    void scrollToTop() { viewport.setViewPosition(0, 0); }
    void showChosen(); // Those that are lit.
    bool isScrolling() const { return viewport.isCurrentlyScrollingOnDrag(); }

    juce::Viewport& view() { return viewport; }
    const juce::TextButton* buttonAt(juce::Point<int> placeInView) const;
    std::optional<juce::Rectangle<int>> areaAt(juce::Point<int> placeInView) const; // Of this button, in the view.

    void resized() override;
    void paint(juce::Graphics&) override;

private:
    void placeButtons();

    juce::String heading, wordsWhenEmpty;
    juce::Viewport viewport;
    juce::Component content;
    Buttons buttons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ButtonShelf)
};

} // namespace iconsequence
