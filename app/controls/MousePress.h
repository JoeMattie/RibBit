#pragma once

namespace iconsequence {

/// What happens to the original when notes or patterns are dragged to another place.
enum class DragAction { move, copy };

/// The button that began a press. Others make no difference until all are up again. A finger counts as the left one.
enum class PressButton { left, middle, right };
PressButton buttonOf(const juce::MouseEvent& press);

struct SelectionKeys {
    bool extend = false;
    bool add = false;
    bool rotateMode = false;

    bool modifiedRotate() const { return rotateMode && add && !extend; }

    static SelectionKeys atPress(const juce::MouseEvent& event, bool rotating)
    {
        if (!event.source.isMouse() || buttonOf(event) != PressButton::left)
            return {};
        return {event.mods.isShiftDown(), event.mods.isCommandDown() || (rotating && event.mods.isCtrlDown()), rotating};
    }
};

inline int rotationSteps(float distance, float cellWidth, int columns)
{
    return juce::roundToInt(distance / cellWidth) % columns;
}

/// How many of the keys that make a clone are held: Ctrl, and also Option on a Mac.
int countCloneKeysDown(const juce::ModifierKeys&);

/// The middle and the right button copy, and so does the key for a clone, whatever the Move/Copy button says.
DragAction dragActionWith(PressButton, const juce::ModifierKeys& held, DragAction chosen);

/// Where a press goes first.
enum class FirstDirection { left, right, upOrDown };

/// Which one that is, for the way from the press to the pointer. Sideways wins when both are the same.
/// None as long as it is no longer than a hand shakes during a click.
std::optional<FirstDirection> firstDirectionOf(juce::Point<float> way);

/// When a finger or a mouse button came down or was let go.
struct PressTime {
    juce::Time time;
    int clickCounter = 0; ///< Of the whole app, so that a press on another control between two shows.

    static PressTime of(const juce::MouseEvent&);

    /// Whether both together are a double click.
    bool isSecondAfter(const PressTime& first) const;
    /// Whether the time for a double click is not over yet, whatever was pressed meanwhile.
    bool isSoonAfter(const PressTime& first) const;
};

} // namespace iconsequence
