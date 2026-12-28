#include "HeardPlayhead.h"

namespace iconsequence {

namespace {
constexpr double longestBelievableDelay = 2.0; // Some drivers report nonsense.
} // namespace

bool HeardPlayhead::update(const Playhead& workedOut, Clock::time_point now, double deviceDelaySeconds,
                           const Playhead& workedOutInBackground)
{
    delay = juce::jlimit(0.0, longestBelievableDelay, deviceDelaySeconds);
    const auto hasChanged = inView.update(workedOut, now, delay);
    return inBackground.update(workedOutInBackground, now, delay) || hasChanged;
}

bool HeardPlayhead::OneSong::update(const Playhead& workedOut, Clock::time_point now, double secondsToEars)
{
    if (workedOut != (waiting.empty() ? current : waiting.back().playhead)) {
        auto heardAt = now + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(secondsToEars));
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
    return before != current;
}

} // namespace iconsequence
