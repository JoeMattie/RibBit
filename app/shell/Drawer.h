#pragma once

namespace iconsequence {

// Shows something right under the button that opens it, or above it where the page ends, and keeps that button lit for
// as long as it lives.
//
// It is as large as the page, so that a click beside its content lands here and not on what is behind. Only the button
// itself stays in reach.
class Drawer final : public juce::Component, private juce::ComponentListener {
public:
    // The content brings its own size.
    Drawer(juce::Button&, std::unique_ptr<juce::Component> drawerContent);
    ~Drawer() override;

    // Both may delete the drawer, but never the button.
    std::function<void()> onClickOutside, onEscape;

    // A screen reader can press the button under a panel. A click there must not reach the panel.
    bool isButtonCovered = false;

    const juce::Button& openedBy() const { return button; }

    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    bool hitTest(int x, int y) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    void componentMovedOrResized(juce::Component&, bool, bool) override { resized(); }
    void mouseDown(const juce::MouseEvent&) override;

    juce::Rectangle<int> placeOfButton() const { return getLocalArea(&button, button.getLocalBounds()); }

    juce::Button& button;
    std::unique_ptr<juce::Component> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Drawer)
};

} // namespace iconsequence
