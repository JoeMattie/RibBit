#include "mixer/HeardCutoffs.h"

#include <doctest/doctest.h>

#include <cmath>
#include <numbers>
#include <vector>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::HeardCutoffs;

namespace {
const HeardCutoffs::Clock::time_point beginning{};
constexpr size_t there = 3;

CutoffOfPlaces at(float hertz)
{
    CutoffOfPlaces all{};
    all[there] = hertz;
    return all;
}
} // namespace

TEST_CASE("the cutoff of a filter is shown when it is heard, and not when it is worked out")
{
    HeardCutoffs cutoffs;
    cutoffs.update(at(500), beginning, 0.1);
    cutoffs.update(at(700), beginning + 50ms, 0.1);
    CHECK_FALSE(cutoffs.inPlace(there).has_value());
    cutoffs.update(at(900), beginning + 100ms, 0.1);
    CHECK(cutoffs.inPlace(there) == Cutoff{500});
    CHECK_FALSE(cutoffs.inPlace(there + 1).has_value());
    cutoffs.update(at(900), beginning + 150ms, 0.1);
    CHECK(cutoffs.inPlace(there) == Cutoff{700});
    cutoffs.update({}, beginning + 1s, 0);
    CHECK_FALSE(cutoffs.inPlace(there).has_value()); // The filter has left.
}

TEST_CASE("the curve of a filter turns up at most 3 times in a second, however fast its cutoff swings")
{
    for (const double seconds : {0.07, 0.11, 0.23, 0.34, 0.5, 2.0}) {
        CAPTURE(seconds);
        HeardCutoffs cutoffs;
        std::vector<int> turnsUp;
        int lowest = 1000, highest = 1000, before = 1000;
        bool goesUp = true;
        for (int time = 0; time < 6000; time += 50) {
            const auto wave = std::sin(2 * std::numbers::pi * time / 1000 / seconds);
            cutoffs.update(at(static_cast<float>(1000 * std::exp2(2 * wave))), beginning + time * 1ms, 0);
            const int cutoff = cutoffs.inPlace(there).value().value();
            if (cutoff != before && (cutoff > before) != std::exchange(goesUp, cutoff > before) && goesUp)
                turnsUp.push_back(time);
            before = cutoff;
            lowest = std::min(lowest, cutoff);
            highest = std::max(highest, cutoff);
        }
        for (size_t turn = 3; turn < turnsUp.size(); ++turn)
            CHECK(turnsUp[turn] - turnsUp[turn - 3] >= 1000);
        if (seconds >= 0.5) { // It leaves nothing out.
            CHECK(std::abs(static_cast<int>(turnsUp.size()) - 6 / seconds) <= 1);
            CHECK(lowest < 270);
            CHECK(highest > 3700);
        }
    }
}

TEST_CASE("the curve of a filter goes with Wobble and Follow, and stands still while the waves are too fast to follow")
{
    constexpr double secondsOfStep = 0.125; // At 120 beats per minute.
    const auto swings = [](const TrackFilter& filter) { return mixer::swings(filter, secondsOfStep); };
    CHECK_FALSE(swings({}));
    CHECK(swings({.wobble = Wobble{1}}));
    CHECK(swings({.wobble = Wobble{-100}}));
    CHECK_FALSE(swings({.wobble = Wobble{50}, .isOn = false}));
    CHECK(swings({.wobble = Wobble{50}, .steps = WobbleSteps{3}}));
    CHECK_FALSE(swings({.wobble = Wobble{50}, .steps = WobbleSteps{2}}));
    CHECK(swings({.wobble = Wobble{50}, .sync = false, .speed = WobbleSpeed{300}}));
    CHECK_FALSE(swings({.wobble = Wobble{50}, .sync = false, .speed = WobbleSpeed{301}}));
    CHECK(swings({.steps = WobbleSteps{2}, .follow = Follow{-20}})); // Nothing comes in waves.
    CHECK_FALSE(swings({.follow = Follow{50}, .isOn = false}));
    CHECK_FALSE(swings({.wobble = Wobble{50}, .steps = WobbleSteps{2}, .follow = Follow{50}}));
}
