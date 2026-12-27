#pragma once

#include "ChordRig.h"

#include <string>

namespace iconsequence::test {

/// The keys with Write on. Tracks, steps, rows and fingers count from 1, as on the screen.
struct WritingRig : ChordRig {
    explicit WritingRig(bool withAutoStep = true, bool withTwoRows = true) : ChordRig(withTwoRows)
    {
        app.workspace.setWriting(true);
        app.toggles.set(Toggle::moveCursorAfterNote, withAutoStep);
    }

    void cursorOn(int track, int step) { app.workspace.tapSlot({track - 1, step - 1}); }
    std::string cursor() const
    {
        const auto now = app.workspace.cursor();
        return std::to_string(now.track + 1) + ":" + std::to_string(now.step + 1);
    }

    /// What four tracks hold on one step, such as "C-1 E-1 - stop".
    juce::String slotsOn(int step, int row = 1) const
    {
        juce::StringArray slots;
        for (int track = (row - 1) * tracksInPattern; track < row * tracksInPattern; ++track)
            slots.add(textOf(at(track, step - 1)));
        return slots.joinIntoString(" ");
    }

    void letGoOfFingers(int count)
    {
        for (int finger = 1; finger <= count; ++finger)
            lift(finger);
    }

    int undoAll()
    {
        int steps = 0;
        for (; app.editor.canUndo(); ++steps)
            app.workspace.undo();
        return steps;
    }

private:
    static juce::String textOf(const Slot& slot)
    {
        if (const auto* note = std::get_if<Note>(&slot))
            return piano::nameOf(note->pitch) + (note->glide ? "~" : "");
        if (std::holds_alternative<Stop>(slot))
            return "stop";
        return std::holds_alternative<PatternBreak>(slot) ? "END" : "-";
    }
};

} // namespace iconsequence::test
