#pragma once

#include "../sound/UntilHeard.h"
#include "synth/mix/WatchedPlaces.h"

#include <array>
#include <cstdint>
#include <optional>

namespace iconsequence::mixer {

// Brightness (0 to 1) of the three pinball bumpers on The Wizard pedal: red, blue, yellow.
using BumperGlow = std::array<float, 3>;

// Turns monotonic Shoot-mode bumper-hit counts into brief, rate-limited flashes across the three bumpers.
// Respects audio output delay via UntilHeard, stays within comfortable flash-rate limits (at most 3 flashes/s),
// and produces strictly zero glow whenever less-movement mode is active.
class BumperLights {
public:
    using Clock = LiveEngine::Clock;

    void update(const BumperHitsOfPlaces& workedOut, Clock::time_point now, double delaySeconds, bool rests);
    void forget();

    const BallPositions& ballsAt(size_t place) const { return places[place].balls; }
    const BumperGlow& glowAt(size_t place) const { return places[place].glow; }

private:
    struct Place {
        BumperCounts lastHits{};
        BallPositions balls{};
        std::optional<Clock::time_point> lastFlash;
        BumperGlow glow{};
    };

    UntilHeard<BumperHitsOfPlaces> waiting;
    std::array<Place, allEffectPlaceCount> places{};
    std::optional<Clock::time_point> lastUpdate;
};

} // namespace iconsequence::mixer
