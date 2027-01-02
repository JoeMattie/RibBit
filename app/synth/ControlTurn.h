#pragma once

#include "../controls/WheelNotches.h"
#include "OpenInstrument.h"

namespace iconsequence {

// Turns one control by finger, mouse wheel or arrow keys, and makes each turn one undo step.
//
// While a turn runs, the song always follows from two things: what was there when the turn began, and the way since
// then. So nothing is left to write when it ends, and back at its start everything is as it was. When automation has
// moved the control, the turn begins at the number on the screen. From then on, only the hand moves it.
//
// Whoever drags says when the turn ends. A turn by wheel or keys ends by itself, a moment after the last
// movement or when the key comes up. Any other change of the song ends it, too, but not a note that somebody plays.
// What follows is a new turn.
class ControlTurn final : private juce::Timer {
public:
    ControlTurn(OpenInstrument&, const ControlInfo&);
    ~ControlTurn() override;

    // 1 is the whole range.
    void dragBy(double distance) { moveBy(distance, true); }
    void turnTo(double position, int holdMilliseconds);
    bool isTurning() const { return running && instrument.isOpen(*running->turn); }
    void end();
    // Ends it, and the control is as it was before.
    void takeBack();

    // Each notch changes a percent by exactly 1, and a list or a control with steps by one of them. The others, such as
    // times, go on by a small part of their range.
    void turnWheel(const juce::MouseWheelDetails&, const juce::ModifierKeys& held);
    // Returns whether it was a key for this. Up and down move by a row where the choices stand in rows.
    bool pressKey(const juce::KeyPress&, int choicesInRow = 1);

    // How far one step of a control with whole steps or stops is. 0 when it has none.
    double stepDistance() const;

private:
    struct WheelTravel {
        double origin;
        double raw = 0;
    };

    struct RefusedWave {
        OpenInstrument::ControlAt control;
        double selected;
        double position;
    };

    struct Running {
        std::shared_ptr<const OpenInstrument::Turn> turn;
        HeardControls::Token hand;
        OpenInstrument::Setting setting; // As it was stored at the start.
        bool isOnlyHeard;                // The value is another one than the stored one.
        double value;                    // The same as a number, or as a place in the list.
        double start;
        double last;
        double position; // Not rounded to a step, so that slow movements add up.
        // From a value between two steps, such as a typed one, how far it is to them.
        double toStepBelow = 0;
        double toStepAbove = 0;
        bool hasMoved = false;
        std::optional<WheelTravel> wheel = std::nullopt;
        WheelNotches notches = {}; // Only for percents.
    };

    void moveBy(double distance, bool isDrag);
    void moveTo(double position, bool isDrag);
    void moveWheelBy(double movement);
    void turnPercents(float movement, bool isSmooth);
    bool goesByPercents() const;
    bool beginMovement(double movement, bool isDrag);
    bool start(bool isDrag);
    double valueNow() const;
    bool isList() const;
    void timerCallback() override;

    OpenInstrument& instrument;
    const ControlInfo& info;
    std::optional<Running> running;
    std::optional<int> heldKey;
    std::optional<RefusedWave> refusedWave;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ControlTurn)
};

} // namespace iconsequence
