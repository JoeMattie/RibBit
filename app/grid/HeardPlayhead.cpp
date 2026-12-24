#include "HeardPlayhead.h"

namespace iconsequence {

namespace {
constexpr double longestBelievableDelay = 2.0; // Some drivers report nonsense.

bool isSame(const Playhead& a, const Playhead& b)
{
    return a.state == b.state && a.position == b.position;
}
} // namespace

bool HeardPlayhead::update(const Playhead& workedOut, Clock::time_point now, double deviceDelaySeconds)
{
    if (!isSame(workedOut, waiting.empty() ? current : waiting.back().playhead)) {
        const std::chrono::duration<double> delay{juce::jlimit(0.0, longestBelievableDelay, deviceDelaySeconds)};
        auto heardAt = now + std::chrono::duration_cast<Clock::duration>(delay);
        // Changes stay in order when the delay shrinks, as when headphones are unplugged.
        if (!waiting.empty())
            heardAt = std::max(heardAt, waiting.back().heardAt);
        waiting.push_back({heardAt, workedOut});
    }

    const auto before = current;
    while (!waiting.empty() && waiting.front().heardAt <= now) {
        current = waiting.front().playhead;
        waiting.pop_front();
    }
    return !isSame(before, current);
}

} // namespace iconsequence
