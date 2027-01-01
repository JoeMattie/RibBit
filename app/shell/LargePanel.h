#pragma once

namespace iconsequence {

// The frame around whatever PanelHost shows: a title or the content's own title row, a Close button and the content.
// Some content has none of the first three. Some has a second part over the grid, or a row over the controls.
class LargePanel final : public juce::Component, private juce::AsyncUpdater {
public:
    LargePanel(const juce::String& title, std::unique_ptr<juce::Component> panelContent, bool showClose = true);

    // Places it on the page. The part for the title can be narrower than the rest. What is beside it stays in reach.
    // What is between the content and its part over the grid stays in reach, too.
    void place(juce::Rectangle<int> titlePart, juce::Rectangle<int> contentPart, juce::Rectangle<int> gridPart = {},
               juce::Rectangle<int> rowPart = {});

    bool showsBoard() const { return overGrid != nullptr && overGrid->isVisible(); }
    void showMixerParts(MixerLayout, bool shelf, juce::Rectangle<int> boardArea);

    // Whether one of its parts lies over this place on the page. What stays in reach between them is not covered.
    bool covers(juce::Rectangle<int> placeOnPage) const;

    // May delete the panel. Comes a moment after the click or key press, and never once the panel is gone.
    std::function<void()> onClose;

    // Asked before Escape closes the panel. True when Escape has ended something else, and the panel stays.
    std::function<bool()> onEscape = [] { return false; };

    void paint(juce::Graphics&) override;
    bool hitTest(int x, int y) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    void handleAsyncUpdate() override;

    juce::TextButton closeButton{"Close"};
    std::unique_ptr<juce::Component> content;
    juce::Component* contentTitleRow = nullptr; // Belongs to the content. Most content has none.
    juce::Component* overGrid = nullptr;        // The same.
    juce::Component* overControls = nullptr;    // The same.
    bool hasTitle;
    juce::Rectangle<int> titleBounds, contentBounds, gridBounds, rowBounds; // With the space around them.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LargePanel)
};

} // namespace iconsequence
