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
    const auto* newest = waiting.newest();
    if (workedOut != (newest == nullptr ? current : *newest))
        waiting.add(workedOut, now, secondsToEars);

    const auto before = current;
    while (const auto next = waiting.next(now))
        current = *next;
    return before != current;
}

} // namespace iconsequence
