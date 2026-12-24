#pragma once

#include "core/model/Values.h"

namespace iconsequence::grid {

// This many semitones or octaves higher. It stops at the lowest and the highest note, and octaves stay whole.
Pitch movedBy(Pitch, int steps, bool byOctaves);

// Changes a pitch by dragging up or down: a semitone for each small piece of the way, or an octave with Shift.
// The pieces are smaller than a slot, so that the pointer stays near the note.
class PitchDrag {
public:
    PitchDrag(Pitch, float y);

    // Says whether the pitch is another one now.
    bool moveTo(float y, bool byOctaves);

    Pitch pitch() const { return reached; }

private:
    Pitch reached;

    // Where Shift was last pressed or let go, so that this changes only what comes after it.
    Pitch turnedAt;
    float turnedAtY;
    float lastY;
    bool isByOctaves = false;
};

} // namespace iconsequence::grid
