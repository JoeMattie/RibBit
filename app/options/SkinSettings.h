#pragma once

namespace iconsequence {

// The section of the settings for the colours of the app. Each card shows a skin in its own colours. A click on one
// changes the whole app at once.
class SkinSettings final : public juce::Component {
public:
    explicit SkinSettings(juce::PropertySet&);
    ~SkinSettings() override;

    void resized() override;

private:
    class Card;

    juce::OwnedArray<Card> cards;
    juce::Label explanation;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SkinSettings)
};

} // namespace iconsequence
