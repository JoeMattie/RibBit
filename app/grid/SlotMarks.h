#pragma once

#include "RaisedKey.h"
#include "core/model/Pattern.h"

namespace iconsequence::grid {

// A note leaves this much of its slot free on each side.
inline constexpr float noteMargin = 1.0f;

inline juce::Rectangle<float> markBounds(juce::Rectangle<float> cell, const Slot& slot)
{
    if (const auto* note = std::get_if<Note>(&slot))
        return cell.translated(cell.getWidth() * static_cast<float>(note->offset.fraction()), 0);
    return cell;
}

// "C-2" for middle C, "C#2" for the key above it.
juce::String noteName(Pitch);

// What a note shows of its instrument.
struct InstrumentLooks {
    const look::InstrumentColours& colours;
    const look::InstrumentArps& arps;
};

// Draws what a slot holds, and nothing for an empty one. Each kind has its own shape, so they can be
// told apart without colour:
//   note   a small raised key with the name on its face, and a rising curve if it glides. The face shows the pitch, and
//          the key around and below it has the colour of the instrument. The louder the note, the higher the key.
//          The key is polished metal when the instrument has Arp on, and its lights show the pitches that play.
//          The top of the face looks like glass. A chord of its own stands as a tiny line below the name.
//   stop   a small square, as on a stop button, on a low grey key, whatever note it ends
//   break  a thick bar on the left, where the pattern ends, and the word END
void drawSlotMark(juce::Graphics&, juce::Rectangle<float> slotBounds, const Slot&, const InstrumentLooks&,
                  const Pixels&, float nameShift = 0);

// A key like a note, in the colour of the back. It says what it changes, or how many controls. One that changes nothing
// yet is hollow, one that is armed is red, and one that glides has the same curve as a note.
void drawAutomationNote(juce::Graphics&, juce::Rectangle<float> slotBounds, const AutomationNote&, bool isArmed,
                        const Pixels&);

} // namespace iconsequence::grid
