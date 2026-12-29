#pragma once

#include "../RackButton.h"
#include "PedalDesign.h"

namespace iconsequence::mixer {

// The lamp of a pedal, and the word On or Off with it.
void drawLamp(juce::Graphics&, const PedalDesign&, bool isOn);

// On, which every effect has. On a pedal it is a switch for the foot with a lamp, or one that slides, and elsewhere a
// button. Where another part of the pedal is the switch, that has the mouse and the look, and this is for the keyboard
// and screen readers.
//
// On some pedals it is a lever for a finger. A click flips that. A hand can also drag it: it follows until it is past
// the middle, and goes over by itself from there. Before that, it falls back when the hand lets go.
class FootSwitch final : public RackButton {
public:
    using RackButton::RackButton;

    std::function<bool()> showsLessMovement = [] { return false; }; // Then a lever goes over at once.

    void standOn(std::shared_ptr<const PedalDesign>); // Null for what is no pedal.
    void show(bool isOn);
    float leverAt() const { return lever; } // From 0 for down to 1 for up.

    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    void paintOverChildren(juce::Graphics&) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    enum class Hand { none, follows, isDone }; // What the rest of the press does, once it is a drag.

    bool hasLever() const { return design != nullptr && design->lever.has_value(); }
    size_t pictureOfLever() const;
    juce::Rectangle<int> fieldForHand() const;
    void setLever(float);
    void goOver();
    void beginToMove();
    void moveOn();
    void paintForFoot(juce::Graphics&, bool isPressed);
    void paintSlide(juce::Graphics&, const PedalDesign::SlideSwitch&);

    std::shared_ptr<const PedalDesign> design;
    float lever = 0, end = 0, leverAtPress = 0; // It goes to the end.
    Hand hand = Hand::none;
    juce::TimedCallback pace{[this] { moveOn(); }};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FootSwitch)
};

} // namespace iconsequence::mixer
