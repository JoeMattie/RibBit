#include "AveragedSoundClock.h"

#include <cmath>

namespace iconsequence {

namespace {
// In seconds.
constexpr double averagedOver = 1.0;
constexpr double clearlyMoved = 0.2; // The sound was interrupted, so averaging would only take longer.
} // namespace

void AveragedSoundClock::follow(const SoundClock& sound)
{
    const auto newSound = sound.secondsMade - made;
    if (newSound <= 0)
        return;
    const auto late = std::chrono::duration<double>(sound.began - began).count();
    const auto weight = !isKnown() || std::abs(late) > clearlyMoved ? 1.0 : 1.0 - std::exp(-newSound / averagedOver);
    began += std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(late * weight));
    made = sound.secondsMade;
}

double AveragedSoundClock::secondsAt(Clock::time_point time) const
{
    return std::chrono::duration<double>(time - began).count();
}

} // namespace iconsequence
