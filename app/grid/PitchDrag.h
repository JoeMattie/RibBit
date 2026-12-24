#pragma once

#include "core/model/Values.h"

namespace iconsequence::grid {

// Changes a pitch by dragging up or down: a semitone for each small piece of the way, or an octave with Shift.
// The pieces are smaller than a slot, so that the pointer stays near the note.
class PitchDrag {
public:
    PitchDrag(Pitch pitchBefore, float y);

    // Says whether the pitch is another one now.
    bool moveTo(float y, bool byOctaves);

    Pitch pitch() const { return reached; }
    int semitones() const { return reached.value() - before.value(); }

private:
    Pitch before;
    Pitch reached;

    // Where Shift was last pressed or let go, so that this changes only what comes after it.
    Pitch turnedAt;
    float turnedAtY;
    float lastY;
    bool isByOctaves = false;
};

} // namespace iconsequence::grid
