#include "StopLines.h"
#include "synth/voices/Tails.h"

namespace iconsequence::grid {

std::vector<StopLine> stopLines(const SlotGrid& slots)
{
    std::vector<StopLine> lines;
    const auto ends = endSteps(slots.slots);
    for (int track = 0; track < trackCount; ++track) {
        std::optional<SlotPosition> ringing;
        for (int step = 0; step < stepCount; ++step) {
            const SlotPosition position{track, step};
            const auto& slot = slots.at(position);
            if (ends[static_cast<size_t>(step)])
                ringing.reset();
            if (std::holds_alternative<Note>(slot))
                ringing = position;
            if (!std::holds_alternative<Stop>(slot) || !ringing)
                continue;
            const auto& note = std::get<Note>(slots.at(*ringing));
            lines.push_back({*ringing, position, note.pitch, note.instrument});
            ringing.reset();
        }
    }
    return lines;
}

} // namespace iconsequence::grid
