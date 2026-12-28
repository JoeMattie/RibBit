#pragma once

#include "../../controls/RightClick.h"
#include "PedalDesign.h"

namespace iconsequence::mixer {

// Edit, for an effect with a large view. On a pedal it is a hatch, which stays pressed in while the view is open, and
// elsewhere a button.
class EditButton final : public WithRightClick<juce::TextButton> {
public:
    EditButton() : WithRightClick("Edit") {}

    void standOn(std::shared_ptr<const PedalDesign>); // Null for what has no hatch.

    // Gives it the edge of what an automation note changes.
    void showInNote(bool);
    bool isInNote() const { return isChangedByNote; }

    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

private:
    std::shared_ptr<const PedalDesign> design;
    bool isChangedByNote = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EditButton)
};

// The glass of a pedal. A press on it does the same, and it has a green edge while the view is open.
class GlassButton final : public juce::Button {
public:
    GlassButton() : Button(juce::String{}) {}

    void standOn(std::shared_ptr<const PedalDesign>); // Null for what is no pedal.
    juce::Rectangle<int> placeOnPedal() const;        // With room for the rings around the glass.

    bool hitTest(int x, int y) override;
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

private:
    juce::Path glass() const;

    std::shared_ptr<const PedalDesign> design;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GlassButton)
};

} // namespace iconsequence::mixer
