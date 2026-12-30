// Bumper flashes on The Wizard (Distortion) pedal: cycling, decay, flash-rate limit, latency alignment, and less-movement.

#include "mixer/BumperLights.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::BumperGlow;
using mixer::BumperLights;

namespace {
const BumperLights::Clock::time_point t0{std::chrono::seconds{100}};

BumperHitsOfPlaces hitsAt(size_t place, std::uint32_t count)
{
    BumperHitsOfPlaces all{};
    all[place] = count;
    return all;
}
} // namespace

TEST_CASE("bumper lights cycle red, blue, yellow on hits, fade out quickly, and stay at most 3 flashes per second")
{
    BumperLights lights;
    constexpr size_t place = 2;

    lights.update(hitsAt(place, 0), t0, 0.0, false);
    CHECK(lights.glowAt(place) == BumperGlow{0.0f, 0.0f, 0.0f});

    // First hit lights red bumper to full brightness.
    lights.update(hitsAt(place, 1), t0 + 10ms, 0.0, false);
    CHECK(lights.glowAt(place)[0] == doctest::Approx(1.0f));
    CHECK(lights.glowAt(place)[1] == 0.0f);
    CHECK(lights.glowAt(place)[2] == 0.0f);

    // Rapid hits within 334 ms do NOT trigger a new flash (prevents fast strobing); red decays cleanly.
    lights.update(hitsAt(place, 5), t0 + 100ms, 0.0, false);
    CHECK(lights.glowAt(place)[0] == doctest::Approx(0.5f));
    CHECK(lights.glowAt(place)[1] == 0.0f);
    CHECK(lights.glowAt(place)[2] == 0.0f);

    lights.update(hitsAt(place, 9), t0 + 200ms, 0.0, false);
    CHECK(lights.glowAt(place) == BumperGlow{0.0f, 0.0f, 0.0f});

    // After >= 334 ms since previous flash, the next hit lights blue.
    lights.update(hitsAt(place, 10), t0 + 350ms, 0.0, false);
    CHECK(lights.glowAt(place)[0] == 0.0f);
    CHECK(lights.glowAt(place)[1] == doctest::Approx(1.0f));
    CHECK(lights.glowAt(place)[2] == 0.0f);

    // Next eligible hit lights yellow.
    lights.update(hitsAt(place, 11), t0 + 700ms, 0.0, false);
    CHECK(lights.glowAt(place)[2] == doctest::Approx(1.0f));

    // And wraps back around to red.
    lights.update(hitsAt(place, 12), t0 + 1050ms, 0.0, false);
    CHECK(lights.glowAt(place)[0] == doctest::Approx(1.0f));
}

TEST_CASE("bumper lights never flash in less-movement mode and respect output delay")
{
    BumperLights lights;
    constexpr size_t place = 0;

    // Less-movement suppresses all flashes completely, even when hits climb.
    for (int step = 0; step < 10; ++step) {
        lights.update(hitsAt(place, static_cast<std::uint32_t>(step * 3)), t0 + std::chrono::milliseconds{step * 400},
                      0.0, true);
        CHECK(lights.glowAt(place) == BumperGlow{0.0f, 0.0f, 0.0f});
    }

    // Leaving less-movement does not burst stale hits that arrived while it was on.
    lights.update(hitsAt(place, 27), t0 + 4400ms, 0.0, false);
    CHECK(lights.glowAt(place) == BumperGlow{0.0f, 0.0f, 0.0f});

    // Output delay holds back a hit until it is heard.
    lights.forget();
    lights.update(hitsAt(place, 1), t0, 0.2, false);
    CHECK(lights.glowAt(place) == BumperGlow{0.0f, 0.0f, 0.0f});
    lights.update(hitsAt(place, 1), t0 + 100ms, 0.2, false);
    CHECK(lights.glowAt(place) == BumperGlow{0.0f, 0.0f, 0.0f});
    lights.update(hitsAt(place, 1), t0 + 210ms, 0.2, false);
    CHECK(lights.glowAt(place)[0] == doctest::Approx(1.0f));
}
