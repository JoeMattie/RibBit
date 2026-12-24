#include "PitchDrag.h"

namespace iconsequence::grid {

namespace {
constexpr float wayForOneStep = 8.0f;
}

PitchDrag::PitchDrag(Pitch pitchBefore, float y)
    : before(pitchBefore), reached(pitchBefore), turnedAt(pitchBefore), turnedAtY(y), lastY(y)
{
}

bool PitchDrag::moveTo(float y, bool byOctaves)
{
    if (std::exchange(isByOctaves, byOctaves) != byOctaves) {
        turnedAt = reached;
        turnedAtY = lastY;
    }
    lastY = y;

    // Whole steps only, so an octave higher is never cut short at the highest note.
    const auto semitones = isByOctaves ? 12 : 1;
    const auto lowest = (Pitch::lowest - turnedAt.value()) / semitones;
    const auto highest = (Pitch::highest - turnedAt.value()) / semitones;
    const auto steps = std::clamp(static_cast<int>((turnedAtY - y) / wayForOneStep), lowest, highest);
    const Pitch now{turnedAt.value() + steps * semitones};
    return std::exchange(reached, now) != now;
}

} // namespace iconsequence::grid
