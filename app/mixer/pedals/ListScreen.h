#pragma once

#include "../SliderBox.h"
#include "PedalDesign.h"

namespace iconsequence::mixer {

// A setting that is one of at least two names, such as the amplifier, speaker box or microphone of a pedal. It is a
// slider for the keyboard, for screen readers and for the way into the song. A hand clicks the glass to open the list
// of all names, and can also step with optional buttons beside the glass.
//
// While it is disabled, it only shows a name.
class ListScreen final : public SliderBox {
public:
    ListScreen(const juce::String& name, const Range&, std::function<juce::String(int)> textOf,
               std::shared_ptr<const PedalDesign>, size_t placeOnPedal = 0);
    ~ListScreen() override { forgetInput(); }

    size_t placeOnPedal() const { return place; }
    void showEffectOn(bool);
    void forgetInput(); // Something else can stand here from now on. The list was not opened for that.

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override {} // The edge of a note comes with that of the keyboard.
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override {} // Two clicks are two steps.
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void enablementChanged() override;

private:
    enum class Part { none, back, glass, next };

    const PedalDesign::ListScreen& screen() const { return design->lists[place]; }
    Part partAt(juce::Point<float>) const; // For a hand.
    void pointAt(Part);
    void paintButton(juce::Graphics&, const PedalDesign::ListScreen::Button&, Part) const;
    void step(int way);
    void openList();
    void choose(int amount);

    const std::shared_ptr<const PedalDesign> design;
    const size_t place;
    bool isEffectOn = false;
    Part pointedAt = Part::none, held = Part::none;
    bool isListOpen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ListScreen)
};

} // namespace iconsequence::mixer
