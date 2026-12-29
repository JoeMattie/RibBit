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

// The small arrow at the right end of a narrow button says that there is a list behind it.
struct ArrowOfList {
    static constexpr int room = 22; // From the edge to the words.
    static void draw(juce::Graphics&, const juce::Button&); // In the colour of `g`.
};

// Shows the name of a sound, or of something else. The small arrow at its end says that there is a list behind it.
class SoundNameButton final : public juce::TextButton {
public:
    // In a narrow one, a long name gets smaller letters, and then dots before a remark in brackets such as "(changed)".
    enum class Room { usual, narrow };

    explicit SoundNameButton(const juce::String& whatHasTheName = "Sound", Room itsRoom = Room::usual)
        : kind(whatHasTheName), size(itsRoom)
    {
    }

    // The tooltip has the name too, because a long one does not fit on the button.
    void showName(const juce::String& name, const juce::String& whatItDoes);

private:
    void resized() override;
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    void fitWords();
    bool haveRoom(const juce::String& words, const juce::Font&) const; // In two lines, as many as a button draws.

    const juce::String kind;
    const Room size;
    juce::String wholeName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundNameButton)
};

} // namespace iconsequence
