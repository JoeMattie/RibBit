#pragma once

namespace iconsequence {

// A button with an arrow, for the one before and the one after.
class ArrowButton final : public juce::Button {
public:
    enum class Points { left, right };

    // The title says what it goes to, such as "Next sound".
    ArrowButton(const juce::String& title, Points);

private:
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    Points direction;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ArrowButton)
};

// Shows the name of a sound, or of something else. The small arrow at its end says that there is a list behind it.
class SoundNameButton final : public juce::TextButton {
public:
    explicit SoundNameButton(const juce::String& whatHasTheName = "Sound") : kind(whatHasTheName) {}

    // The tooltip has the name too, because a long one does not fit on the button.
    void showName(const juce::String& name, const juce::String& whatItDoes);

private:
    void resized() override;
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    const juce::String kind;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundNameButton)
};

} // namespace iconsequence
