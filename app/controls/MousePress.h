#pragma once

namespace iconsequence {

/// What happens to the original when notes or patterns are dragged to another place.
enum class DragAction { move, copy };

/// The right button copies, and so does Ctrl, or Option on a Mac, whatever the Move/Copy button says.
DragAction dragActionWith(const juce::ModifierKeys& held, DragAction chosen);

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
