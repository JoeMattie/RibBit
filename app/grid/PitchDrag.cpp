#include "PitchDrag.h"

namespace iconsequence::grid {

namespace {
constexpr float wayForOneStep = 8.0f;
}

std::vector<NotePitch> movedBy(std::vector<NotePitch> notes, int steps, bool byOctaves)
{
    const auto [lowest, highest] = std::ranges::minmax(notes, {}, &NotePitch::pitch);
    const auto semitones = byOctaves ? 12 : 1;
    const auto down = (Pitch::lowest - lowest.pitch.value()) / semitones;
    const auto up = (Pitch::highest - highest.pitch.value()) / semitones;
    const auto way = std::clamp(steps, down, up) * semitones;
    for (auto& note : notes)
        note.pitch = Pitch{note.pitch.value() + way};
    return notes;
}

PitchDrag::PitchDrag(std::vector<NotePitch> notes, float y)
    : reached(notes), turnedAt(std::move(notes)), turnedAtY(y), lastY(y)
{
}

bool PitchDrag::moveTo(float y, bool byOctaves)
{
    if (std::exchange(isByOctaves, byOctaves) != byOctaves) {
        turnedAt = reached;
        turnedAtY = lastY;
    }
    lastY = y;

    auto now = movedBy(turnedAt, static_cast<int>((turnedAtY - y) / wayForOneStep), isByOctaves);
    const auto before = std::exchange(reached, std::move(now));
    return reached != before;
}

} // namespace iconsequence::grid
