#include "HeardCutoffs.h"

namespace iconsequence::mixer {

namespace {
constexpr double shortestWave = 1.0 / 3; // In seconds.
}

bool swings(const TrackFilter& filter, double secondsOfStep)
{
    if (filter.wobble == Wobble{0})
        return filter.isOn && filter.follow != Follow{0};
    const double seconds = filter.sync ? filter.steps.of(secondsOfStep) : 100.0 / filter.speed.value();
    return filter.isOn && seconds >= shortestWave;
}

void HeardCutoffs::update(const CutoffOfPlaces& workedOut, Clock::time_point now, double delaySeconds)
{
    waiting.add(workedOut, now, delaySeconds);
    while (const auto heard = waiting.next(now))
        for (size_t place = 0; place < places.size(); ++place)
            places[place].follow((*heard)[place], now);
}

void HeardCutoffs::clear()
{
    *this = {};
}

std::optional<Cutoff> HeardCutoffs::inPlace(size_t place) const
{
    const float hertz = places[place].hertz;
    return hertz > 0 ? std::optional{Cutoff::clamped(juce::roundToInt(hertz))} : std::nullopt;
}

void HeardCutoffs::Swing::follow(float next, Clock::time_point now)
{
    const bool isThere = hertz > 0 && next > 0;
    const bool wantsUp = next > hertz;
    if (isThere && !juce::exactlyEqual(next, hertz) && wantsUp != goesUp) {
        auto& lastTurn = wantsUp ? lastTurnUp : lastTurnDown;
        if (lastTurn && std::chrono::duration<double>(now - *lastTurn).count() < shortestWave)
            return;
        lastTurn = now;
        goesUp = wantsUp;
    }
    hertz = next;
}

} // namespace iconsequence::mixer
