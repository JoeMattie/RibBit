#include "StepPictures.h"

#include <cstdlib>
#include <utility>

namespace iconsequence::mixer {

void StepPictures::play(int step, int halfSteps, PlayDirection direction)
{
    const bool wasPlaying = std::exchange(isPlaying, true);
    const bool isSameStep = std::exchange(lastStep, step) == step;
    const int toTheRight = picture.value_or(halfSteps) - halfSteps;
    const int ahead = direction == PlayDirection::forwards ? toTheRight : -toTheRight;
    waits = (wasPlaying ? waits : isSameStep) && (ahead == 1 || ahead == 2);
    if (!waits)
        picture = halfSteps;
}

void StepPictures::stand(int step, PlayDirection direction)
{
    const bool wasPlaying = std::exchange(isPlaying, false);
    const bool isSameStep = std::exchange(lastStep, step) == step;
    const int first = 2 * step + lineOfEntry(0, direction); // The one with which the song comes into the step.
    // Between the last look and Stop, the song has gone on a little.
    const bool isJustStopped = wasPlaying && picture && std::abs(first - *picture) <= 2;
    if (!isSameStep && !isJustStopped)
        picture = first;
}

} // namespace iconsequence::mixer
