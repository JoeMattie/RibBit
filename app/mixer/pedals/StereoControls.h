#pragma once

#include "../../controls/Tooltips.h"
#include "PedalParts.h"
#include "PedalDesign.h"

#include <array>
#include <vector>

namespace iconsequence::mixer {

// How a car stereo with one dial for all settings looks. The pictures are its lights.
struct StereoArt {
    PedalLetters letters;
    PedalPicture dial, pad;
    std::array<PedalPicture, 4> heldSides; // Of the pad: right, down, left and up.
    std::array<PedalPicture, 7> keys;
};

// One of the seven keys. It is the slider of its setting, but a press only chooses that. The dial, the pad and the
// wheel change the one that is chosen, and the arrow keys the one with the keyboard, which is the same.
class StereoKey final : public SliderBox {
public:
    StereoKey(const juce::String& name, const Range&, std::function<juce::String(int)> textOf, size_t place,
              const StereoArt&);

    const juce::String name;
    const size_t place; // From the left. Two settings can share one, and only one of them is shown then.

    std::function<void()> onChoose = [] {}; // Also when something other than the pedal has changed the amount.
    // JUCE gives the keyboard to the first key after a press beside all keys. That chooses nothing.
    std::function<void()> onKeyboardByPress = [] {};
    void showChosen(bool);

    // A hand turns the dial. Each of these also takes what comes with every other slider, such as Escape.
    void hold(const juce::MouseEvent&);
    void turn(const juce::MouseEvent&, float waySinceHold);
    void letGo(const juce::MouseEvent&);
    void bringBackUsual(const juce::MouseEvent&);
    bool isHeldBy(const juce::MouseEvent& event) const { return !isFromOther(event); }
    bool isPressOfOther(const juce::MouseEvent& press) const { return isPressFromOther(press); }

    void turnWheel(const juce::MouseEvent&, const juce::MouseWheelDetails&);
    void step(int way); // 1 or -1.

    float wayForOne() const;      // Of a hand, in page units.
    juce::Range<float> wayLeft(); // To the lowest and to the highest amount.
    using SliderBox::tapSlip;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override {} // The edge of a note would lie on the word.
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override {}
    void mouseUp(const juce::MouseEvent&) override {}
    void mouseDoubleClick(const juce::MouseEvent&) override {}
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void focusGained(FocusChangeType) override;

private:
    void valueChanged() override;
    juce::Rectangle<int> field() const; // For a hand.
    juce::Rectangle<int> frame() const; // Of the keyboard and of an automation note.
    juce::Font fontOfWord() const;

    const StereoArt& art;
    bool isChosen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StereoKey)
};

// A hand drags it in a straight line, wherever that begins, and the mark turns with the value. The mark has no fixed
// place for a value, because the dial serves all settings.
class StereoDial final : public juce::Component, public juce::SettableTooltipClient, public ShowsBeside {
public:
    StereoDial(const StereoArt&, std::function<StereoKey&()> chosen);

    void setLit(bool);
    void follow(const StereoKey& lit);    // Whatever has changed its value. Another key does not move the mark.
    float mark() const { return markAt; } // In degrees from straight up, clockwise.
    juce::Rectangle<int> placeBeside() const override;

    void paint(juce::Graphics&) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void moveMark(float way);

    const StereoArt& art;
    const std::function<StereoKey&()> chosen;
    bool isLit = false;
    float markAt = -120;
    const StereoKey* followed = nullptr;
    float wayOfMark = 0; // From zero of that key, as a hand would drag it.

    SafePointer<StereoKey> held; // While a hand is on the dial, also after another key was pressed.
    bool isTurning = false;      // The hand has moved so far that it was no tap.
    juce::Point<float> hand;     // Where it was last.
    float turned = 0;            // The way since the press, as far as there was something to change.
    juce::Range<float> leeway;   // How far that can go.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StereoDial)
};

// A round button with four sides. Its diagonals are the borders.
class StereoPad final : public juce::Component {
public:
    explicit StereoPad(const StereoArt&);
    ~StereoPad() override;

    std::function<void(int side)> onPress = [](int) {}; // Again and again while a hand holds up or down.
    bool pressCounts() const; // Not after this, until a hand presses again:
    void forgetPress();

    void setLit(bool);
    juce::Button& side(int number); // Right, down, left and up.

    void paint(juce::Graphics&) override;

private:
    class Side;

    const StereoArt& art;
    bool isLit = false;
    juce::OwnedArray<Side> sides;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StereoPad)
};

// The name and the amount of the setting that is chosen.
class StereoValue final : public juce::Component {
public:
    StereoValue(const StereoArt&, std::function<StereoKey&()> chosen);

    void show(const juce::String& name, const juce::String& amount);
    juce::String text() const { return name + " " + amount; }

    void paint(juce::Graphics&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    const StereoArt& art;
    const std::function<StereoKey&()> chosen;
    juce::String name, amount;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StereoValue)
};

// All of them together. Which setting is chosen belongs to the screen, and not to the song.
class StereoControls final : public PedalParts {
    const std::shared_ptr<const StereoArt> art; // First, because all the others draw with it.

public:
    explicit StereoControls(std::shared_ptr<const StereoArt>);

    std::unique_ptr<SliderBox> boxFor(const juce::String& name, const SliderBox::Range&,
                                      std::function<juce::String(int)> textOf, size_t row) override;
    void show(const Effect&) override;
    void forgetInput() override { pad.forgetPress(); }
    juce::String howToChange(const juce::String& usual) const override;

    StereoKey& chosen() const;

    StereoDial dial{*art, [this]() -> StereoKey& { return chosen(); }};
    StereoPad pad{*art};
    StereoValue value{*art, [this]() -> StereoKey& { return chosen(); }};

private:
    void pressPad(int side);
    void choose(size_t place);
    void showValue();

    std::vector<StereoKey*> keys;
    size_t chosenPlace = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StereoControls)
};

} // namespace iconsequence::mixer
