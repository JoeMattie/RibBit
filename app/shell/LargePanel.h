#pragma once

namespace iconsequence {

// The frame around whatever PanelHost shows: a title, a Close button and the content.
class LargePanel final : public juce::Component {
public:
    LargePanel(const juce::String& title, std::unique_ptr<juce::Component> panelContent);

    std::function<void()> onClose;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    juce::TextButton closeButton{"Close"};
    std::unique_ptr<juce::Component> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LargePanel)
};

} // namespace iconsequence
