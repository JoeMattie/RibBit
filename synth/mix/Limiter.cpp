#include "synth/mix/Limiter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace iconsequence {

namespace {

constexpr double lookAheadSeconds = 0.002;
constexpr double recoverySeconds = 0.1;

} // namespace

int Limiter::delayFrames(double sampleRate)
{
    return static_cast<int>(std::lround(lookAheadSeconds * sampleRate));
}

Limiter::Limiter(double sampleRate)
    : window(static_cast<std::size_t>(delayFrames(sampleRate)) + 1)
    , waitingLeft(window)
    , waitingRight(window)
    , candidates(window)
    , recovery(1 - std::exp(-1 / (recoverySeconds * sampleRate)))
    , recent(window, full)
    , sum(full * static_cast<Gain>(window))
{
}

// Each sample gets the average of the gains around it, over one window. Each of those is no higher than
// the lowest gain that is needed within a window of it, and that always includes the sample itself. So the
// average is low enough for the sample, and moves without a jump.
void Limiter::process(StereoBlock block)
{
    for (std::size_t index = 0; index < block.left.size(); ++index, ++frame) {
        float& left = block.left[index];
        float& right = block.right[index];

        const Gain lowest = lowestInWindow(gainFor(std::max(std::abs(left), std::abs(right))));
        const auto rise = static_cast<Gain>(std::ceil(static_cast<double>(full - recovering) * recovery));
        recovering = std::min(lowest, recovering + rise);

        const std::size_t newest = frame % window;
        sum += recovering - recent[newest];
        recent[newest] = recovering;
        const double gain = static_cast<double>(sum) / static_cast<double>(full * static_cast<Gain>(window));

        waitingLeft[newest] = left;
        waitingRight[newest] = right;
        const std::size_t oldest = (frame + 1) % window;
        const auto limited = [gain](float sample) {
            // Rounding could take it a hair above the ceiling.
            return std::clamp(static_cast<float>(gain * static_cast<double>(sample)), -ceiling, ceiling);
        };
        left = limited(waitingLeft[oldest]);
        right = limited(waitingRight[oldest]);
    }
}

Limiter::Gain Limiter::gainFor(float loudest)
{
    if (!(loudest > ceiling)) // Also true for something that is not a number.
        return full;
    return static_cast<Gain>(static_cast<double>(full) * static_cast<double>(ceiling) / static_cast<double>(loudest));
}

Limiter::Gain Limiter::lowestInWindow(Gain newest)
{
    if (firstCandidate != endOfCandidates && candidates[firstCandidate % window].frame + window <= frame)
        ++firstCandidate;
    // An older gain that is not lower can never be the lowest again.
    while (firstCandidate != endOfCandidates && candidates[(endOfCandidates - 1) % window].gain >= newest)
        --endOfCandidates;
    candidates[endOfCandidates % window] = {newest, frame};
    ++endOfCandidates;
    return candidates[firstCandidate % window].gain;
}

} // namespace iconsequence
