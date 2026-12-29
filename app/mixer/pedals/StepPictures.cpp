#include "StepPictures.h"

#include <cstdlib>
#include <utility>

namespace iconsequence::mixer {

void StepPictures::play(int step, int halfSteps)
{
    const bool wasPlaying = std::exchange(isPlaying, true);
    const bool isSameStep = std::exchange(lastStep, step) == step;
    const int ahead = picture.value_or(halfSteps) - halfSteps;
    waits = (wasPlaying ? waits : isSameStep) && (ahead == 1 || ahead == 2);
    if (!waits)
        picture = halfSteps;
}

void StepPictures::stand(int step)
{
    const bool wasPlaying = std::exchange(isPlaying, false);
    const bool isSameStep = std::exchange(lastStep, step) == step;
    const int first = 2 * step;
    // Between the last look and Stop, the song has gone on a little.
    const bool isJustStopped = wasPlaying && picture && std::abs(first - *picture) <= 2;
    if (!isSameStep && !isJustStopped)
        picture = first;
}

} // namespace iconsequence::mixer
