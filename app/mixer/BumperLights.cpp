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
            if (latest)
                places[place].lastHits = (*latest)[place];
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
        const std::uint32_t hits = (*latest)[place];
        if (hits < state.lastHits) {
            state.lastHits = hits;
            if (hits == 0)
                state.glow = {};
            continue;
        }
        if (hits == state.lastHits)
            continue;

        state.lastHits = hits;
        if (!state.lastFlash || now - *state.lastFlash >= minFlashGap) {
            state.glow[static_cast<size_t>(state.nextBumper)] = 1.0f;
            state.nextBumper = (state.nextBumper + 1) % static_cast<int>(state.glow.size());
            state.lastFlash = now;
        }
    }
}

void BumperLights::forget()
{
    waiting = {};
    places = {};
    lastUpdate.reset();
}

} // namespace iconsequence::mixer
