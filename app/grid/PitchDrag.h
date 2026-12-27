#pragma once

#include "core/edit/SlotCommands.h"

#include <vector>

namespace iconsequence::grid {

// How far the pointer goes for a semitone, or for an octave with Shift. Less than a slot, so it stays near the note.
inline constexpr float wayForOneStep = 8.0f;

// These notes this many semitones or octaves higher. The distances between them stay, so all of them stop when the
// first one reaches the lowest or the highest note. Octaves stay whole. Needs at least one note.
std::vector<NotePitch> movedBy(std::vector<NotePitch>, int steps, bool byOctaves);

// Changes pitches by dragging up or down: a semitone for each piece of the way, or an octave with Shift.
class PitchDrag {
public:
    PitchDrag(std::vector<NotePitch>, float y);

    // Says whether the pitches are other ones now.
    bool moveTo(float y, bool byOctaves);

    // In the order in which they came.
    const std::vector<NotePitch>& pitches() const { return reached; }

private:
    std::vector<NotePitch> reached;

    // Where Shift was last pressed or let go, so that this changes only what comes after it.
    std::vector<NotePitch> turnedAt;
    float turnedAtY;
    float lastY;
    bool isByOctaves = false;
};

} // namespace iconsequence::grid
