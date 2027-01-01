#include "BumperLights.h"

#include <algorithm>
#include <chrono>

namespace iconsequence::mixer {

namespace {
using namespace std::chrono_literals;
using Seconds = std::chrono::duration<double>;

constexpr auto minFlashGap = 334ms; // At most 3 flashes per second across the pedal.
constexpr double fadeSeconds = 0.18;
} // namespace

void BumperLights::update(const BumperHitsOfPlaces& workedOut, Clock::time_point now, double delaySeconds, bool rests)
{
    waiting.add(workedOut, now, delaySeconds);
    std::optional<BumperHitsOfPlaces> latest;
    while (auto next = waiting.next(now))
        latest = *next;
    const double dt = std::clamp(Seconds{now - lastUpdate.value_or(now)}.count(), 0.0, 0.5);
    lastUpdate = now;

    if (rests) {
        for (size_t place = 0; place < places.size(); ++place) {
            places[place].glow = {};
            places[place].balls = {};
            if (latest)
                places[place].lastHits = (*latest)[place].hits;
        }
        return;
    }

    const float decay = static_cast<float>(dt / fadeSeconds);
    for (size_t place = 0; place < places.size(); ++place) {
        auto& state = places[place];
        for (float& channel : state.glow)
            channel = std::max(0.0f, channel - decay);

        if (!latest)
            continue;
        const auto& frame = (*latest)[place];
        state.balls = frame.balls;
        const bool canFlash = !state.lastFlash || now - *state.lastFlash >= minFlashGap;
        for (size_t i = 0; i < frame.hits.size(); ++i) {
            if (frame.hits[i] < state.lastHits[i])
                state.glow[i] = 0;
            if (frame.hits[i] > state.lastHits[i]) {
                // Keep rapid rebounds visible as a low glow between full flashes.
                state.glow[i] = canFlash ? 1.0f : std::max(0.4f, state.glow[i]);
                if (canFlash)
                    state.lastFlash = now;
            }
        }
        state.lastHits = frame.hits;
    }
}

void BumperLights::forget()
{
    waiting = {};
    places = {};
    lastUpdate.reset();
}

} // namespace iconsequence::mixer
