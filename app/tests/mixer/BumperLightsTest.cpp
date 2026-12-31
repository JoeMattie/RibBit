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
    all[place].hits[0] = count;
    return all;
}
} // namespace

TEST_CASE("bumper lights follow the actual collisions and limit full flashes during rapid rebounds")
{
    BumperLights lights;
    BumperHitsOfPlaces frames{};
    auto& frame = frames[2];
    frame.hits[2] = 1;
    lights.update(frames, t0, 0, false);
    CHECK(lights.glowAt(2) == BumperGlow{0, 0, 1});
    frame.hits[0] = 1;
    lights.update(frames, t0 + 90ms, 0, false);
    CHECK(lights.glowAt(2)[2] == doctest::Approx(0.5f));
    CHECK(lights.glowAt(2)[0] > 0);
    CHECK(lights.glowAt(2)[0] < 0.5f);
    lights.update(frames, t0 + 300ms, 0, false);
    CHECK(lights.glowAt(2) == BumperGlow{});
    frame.hits[1] = 1;
    lights.update(frames, t0 + 350ms, 0, false);
    CHECK(lights.glowAt(2) == BumperGlow{0, 1, 0});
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
