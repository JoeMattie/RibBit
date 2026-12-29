#include "mixer/ReverbNeedles.h"
#include "mixer/pedals/PedalNeedle.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::needleReach;
using mixer::ReverbNeedles;

namespace {
const ReverbNeedles::Clock::time_point start{};
const LoudnessOfPlaces full{0, 1}; // The reverb in the second place is as loud as a track can be.

// Needles for which there is a picture every 50 ms, as in the mixer.
struct MovingNeedles {
    MovingNeedles() { needles.update({}, start, 0); }

    float next(const LoudnessOfPlaces& loudness, double delay = 0)
    {
        hasMoved = needles.update(loudness, now += 50ms, delay);
        return needles.decibels()[1];
    }

    ReverbNeedles needles;
    ReverbNeedles::Clock::time_point now = start;
    bool hasMoved = false;
};
} // namespace

TEST_CASE("the needle of a reverb rises fast to how loud it is, but does not jump")
{
    MovingNeedles moving;
    CHECK(moving.next({}) == needleReach.getStart());
    CHECK_FALSE(moving.hasMoved);
    CHECK(moving.next(full) == doctest::Approx(-44));
    CHECK(moving.hasMoved);
    CHECK(moving.next(full) == doctest::Approx(-34));
    for (int picture = 0; picture < 4; ++picture)
        moving.next(full);
    CHECK(moving.needles.decibels()[1] == doctest::Approx(0));
    moving.next(full);
    CHECK_FALSE(moving.hasMoved);
    CHECK(moving.needles.decibels()[0] == needleReach.getStart());
}

TEST_CASE("the needle falls slowly when its reverb ends at once, and then rests")
{
    MovingNeedles moving;
    for (int picture = 0; picture < 10; ++picture)
        moving.next(full);
    CHECK(moving.next({}) == doctest::Approx(-2));
    CHECK(moving.next({}) == doctest::Approx(-4));
    for (int picture = 0; picture < 30; ++picture)
        moving.next({});
    CHECK(moving.needles.decibels()[1] == needleReach.getStart());
    CHECK_FALSE(moving.hasMoved);
}

TEST_CASE("each place of the rack and of Master has a needle, which moves with its own reverb only")
{
    for (size_t place = 0; place < LoudnessOfPlaces{}.size(); ++place) {
        CAPTURE(place);
        LoudnessOfPlaces loudness{};
        loudness[place] = 1;
        MovingNeedles moving;
        for (int picture = 0; picture < 10; ++picture)
            moving.next(loudness);
        const auto& decibels = moving.needles.decibels();
        REQUIRE(decibels.size() == static_cast<size_t>(allEffectPlaceCount));
        CHECK(decibels[place] == doctest::Approx(0));
        CHECK(std::ranges::count(decibels, needleReach.getStart()) == allEffectPlaceCount - 1);
    }
}

TEST_CASE("the needle waits until the reverb is heard, and stops at both ends of its way")
{
    MovingNeedles moving;
    CHECK(moving.next({0, 100}, 0.1) == needleReach.getStart());
    CHECK(moving.next({0, 100}, 0.1) == needleReach.getStart());
    for (int picture = 0; picture < 10; ++picture)
        moving.next({0, 100}, 0.1);
    CHECK(moving.needles.decibels()[1] == needleReach.getEnd());
    moving.needles.clear();
    CHECK(moving.needles.decibels()[1] == needleReach.getStart());
    CHECK(moving.next({}, 0.1) == needleReach.getStart()); // Nothing of the song before comes any more.
}

TEST_CASE("the needle hardly moves when a picture between two blocks of sound gets a far smaller number")
{
    MovingNeedles moving;
    for (int picture = 0; picture < 10; ++picture)
        moving.next(full);
    for (int block = 0; block < 5; ++block) { // As with a large buffer.
        CHECK(moving.next({0, 0.001f}) >= -2.01f);
        CHECK(moving.next(full) == doctest::Approx(0));
    }
}
