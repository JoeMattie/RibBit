#pragma once

#include "OpenInstrument.h"

namespace iconsequence {

// Turns one control by finger, mouse wheel or arrow keys, and makes each turn one undo step.
//
// Whoever drags says when the turn ends. A turn by wheel or keys ends by itself, a moment after the last
// movement or when the key comes up.
class ControlTurn final : private juce::Timer {
public:
    ControlTurn(OpenInstrument&, const ControlInfo&);
    ~ControlTurn() override;

    // 1 is the whole range.
    void moveBy(double distance);
    void end();

    void turnWheel(const juce::MouseWheelDetails&);
    // Returns whether it was a key for this. Up and down move by a row where the choices stand in rows.
    bool pressKey(const juce::KeyPress&, int choicesInRow = 1);

    // How far one step of a control with whole steps or stops is. 0 when it has none.
    double stepDistance() const;

private:
    struct Running {
        double position;  // Not rounded to a step, so that slow movements add up.
        double lastValue; // What the control was set to. Another value means that somebody else changed it.
        // A stop control that started between two stops, while its typed value still stands.
        bool betweenStops = false;
        int lowerStop = 0;
        int upperStop = 0;
        int moveDirection = 0; // 1 up, -1 down.
        double traveled = 0;   // In stops, from the stop behind the typed value, in moveDirection.
    };

    void start();
    void timerCallback() override;

    OpenInstrument& instrument;
    const ControlInfo& info;
    std::optional<Running> running;
    std::optional<int> heldKey;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlTurn)
};

} // namespace iconsequence
