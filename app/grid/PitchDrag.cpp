#include "PitchDrag.h"

namespace iconsequence::grid {

namespace {
constexpr float wayForOneStep = 8.0f;
}

Pitch movedBy(Pitch pitch, int steps, bool byOctaves)
{
    const auto semitones = byOctaves ? 12 : 1;
    const auto lowest = (Pitch::lowest - pitch.value()) / semitones;
    const auto highest = (Pitch::highest - pitch.value()) / semitones;
    return Pitch{pitch.value() + std::clamp(steps, lowest, highest) * semitones};
}

PitchDrag::PitchDrag(Pitch pitch, float y) : reached(pitch), turnedAt(pitch), turnedAtY(y), lastY(y) {}

bool PitchDrag::moveTo(float y, bool byOctaves)
{
    if (std::exchange(isByOctaves, byOctaves) != byOctaves) {
        turnedAt = reached;
        turnedAtY = lastY;
    }
    lastY = y;

    const auto now = movedBy(turnedAt, static_cast<int>((turnedAtY - y) / wayForOneStep), isByOctaves);
    return std::exchange(reached, now) != now;
}

} // namespace iconsequence::grid
