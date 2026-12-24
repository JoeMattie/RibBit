#pragma once

namespace iconsequence {

// The frame around whatever PanelHost shows: a title, the content's own title row if it has one, a Close
// button and the content.
class LargePanel final : public juce::Component, private juce::AsyncUpdater {
public:
    LargePanel(const juce::String& title, std::unique_ptr<juce::Component> panelContent);

    // May delete the panel. Comes a moment after the click or key press, and never once the panel is gone.
    std::function<void()> onClose;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    void handleAsyncUpdate() override;

    juce::TextButton closeButton{"Close"};
    std::unique_ptr<juce::Component> content;
    juce::Component* contentTitleRow = nullptr; // Belongs to the content. Most content has none.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LargePanel)
};

} // namespace iconsequence
