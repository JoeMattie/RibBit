#pragma once

#include "ToolButton.h"
#include "Workspace.h"

namespace iconsequence {

/// Reverse. Its tooltip tells only about the tap, and that is on purpose.
///
/// A tap switches it on, or off from either mode. A hold changes to the sound backwards, or from there to the notes
/// backwards. So does a double tap, counted from before its first tap, which has done its own work at once.
class ReverseButton final : public ToolButton, private juce::Timer {
public:
    static constexpr int millisecondsToHold = 1000;

    explicit ReverseButton(Workspace&);

    /// Call it when the mode of the workspace may have changed.
    void refresh();

private:
    struct Press {
        juce::Time began;
        Reverse before; ///< What it counts from.
        bool isSecond;  ///< Of a double tap.
    };

    Press pressAt(juce::Time) const;
    void tap();
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void buttonStateChanged() override;
    void timerCallback() override;

    Workspace& workspace;
    std::optional<Press> held; ///< By the mouse or a finger, until it has done something.
    std::optional<Press> firstTap;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ReverseButton)
};

} // namespace iconsequence
