#pragma once

#include "../controls/WritingRig.h"
#include "PretendKeyboards.h"

namespace iconsequence::test {

/// The keys on the screen with Write and Auto step on, and two MIDI keyboards.
struct MidiRig : WritingRig {
    explicit MidiRig(bool withAutoStep = true, bool withTwoRows = false) : WritingRig(withAutoStep, withTwoRows)
    {
        midi.plugIn("Keyboard A");
        midi.plugIn("Keyboard B");
        model.openMidi(midi.inputs());
    }

    void hit(int number, int velocity = 100) { midi.send("Keyboard A", keyDown(number, velocity)); }
    void letGoOfKey(int number) { midi.send("Keyboard A", keyUp(number)); }
    void hitOnB(int number, int velocity = 100) { midi.send("Keyboard B", keyDown(number, velocity)); }
    void letGoOnB(int number) { midi.send("Keyboard B", keyUp(number)); }

    PretendKeyboards midi;
};

} // namespace iconsequence::test
