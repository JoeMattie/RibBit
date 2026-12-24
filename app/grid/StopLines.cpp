#include "StopLines.h"

namespace iconsequence::grid {

std::vector<StopLine> stopLines(const Pattern& pattern)
{
    std::vector<StopLine> lines;
    const auto end = playedStepCount(pattern);
    for (int track = 0; track < trackCount; ++track) {
        std::optional<SlotPosition> ringing;
        for (int step = 0; step < stepCount; ++step) {
            const SlotPosition position{track, step};
            const auto& slot = pattern.at(position);
            if (step == end || std::holds_alternative<PatternBreak>(slot))
                ringing.reset();
            if (std::holds_alternative<Note>(slot))
                ringing = position;
            if (!std::holds_alternative<Stop>(slot) || !ringing)
                continue;
            const auto& note = std::get<Note>(pattern.at(*ringing));
            lines.push_back({*ringing, position, note.pitch, note.instrument});
            ringing.reset();
        }
    }
    return lines;
}

} // namespace iconsequence::grid
