#include "core/model/Pattern.h"

namespace iconsequence {

int playedStepCount(const Pattern& pattern)
{
    for (int step = 0; step < stepCount; ++step)
        for (int track = 0; track < trackCount; ++track)
            if (std::holds_alternative<PatternBreak>(pattern.at({track, step})))
                return step;
    return stepCount;
}

} // namespace iconsequence
