#include "BeatGlow.h"
#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

float glowOfBeat(const LineMotion::Step& now, const NeonLight::Way& way, double secondsOfStep)
{
    constexpr double mostInSecond = 3.01; // The rest is for what the numbers lose on their way.
    const int patternSteps = std::max(1, way.patternSteps);
    const int beats = (patternSteps + stepsPerBeat - 1) / stepsPerBeat;
    if (beats > mostInSecond * patternSteps * secondsOfStep)
        return 1;

    // Backwards, a beat begins at the right edge of its step, and the song goes to the left from there.
    const bool goesForwards = way.direction == PlayDirection::forwards;
    const int beatsBefore = (goesForwards ? now.number : now.number + stepsPerBeat - 1) / stepsPerBeat;
    const int begins = lineOfEntry(beatsBefore * stepsPerBeat, way.direction);
    const int ends = begins + (goesForwards ? stepsPerBeat : -stepsPerBeat);
    const auto tickAt = [&](int line) { return static_cast<double>(stepStartTick(line, way.shuffle)); };
    const double here = std::lerp(tickAt(now.number), tickAt(now.number + 1), now.over);
    const double share = std::clamp((here - tickAt(begins)) / (tickAt(ends) - tickAt(begins)), 0.0, 1.0);
    const double stays = (1 + std::cos(share * juce::MathConstants<double>::pi)) / 2;
    return std::lerp(glowBetweenBeats, 1.0f, static_cast<float>(stays));
}

} // namespace iconsequence::mixer
