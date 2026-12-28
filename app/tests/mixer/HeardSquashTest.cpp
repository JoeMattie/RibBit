#include "mixer/HeardSquash.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::HeardSquash;

namespace {
const HeardSquash::Clock::time_point beginning{};
} // namespace

TEST_CASE("the squashing of a compressor is shown when it is heard, and not when it is worked out")
{
    HeardSquash squash;
    CHECK_FALSE(squash.update({0, 6}, beginning, 0.1));
    CHECK_FALSE(squash.update({0, 2}, beginning + 50ms, 0.1));
    CHECK(squash.decibels() == SquashOfPlaces{});
    CHECK(squash.update({}, beginning + 100ms, 0.1));
    CHECK(squash.decibels() == SquashOfPlaces{0, 6});
    CHECK_FALSE(squash.update({}, beginning + 120ms, 0.1)); // Nothing newer is heard yet.
    CHECK(squash.decibels() == SquashOfPlaces{0, 6});
    CHECK(squash.update({}, beginning + 150ms, 0.1));
    CHECK(squash.decibels() == SquashOfPlaces{0, 2});
}

TEST_CASE("a picture shows the most of all that has been heard since the one before")
{
    HeardSquash squash;
    squash.update({1, 6}, beginning, 0.1);
    squash.update({4, 2}, beginning + 10ms, 0.1);
    squash.update({2, 3}, beginning + 20ms, 0.1);
    CHECK(squash.update({}, beginning + 110ms, 0.1));
    CHECK(squash.decibels() == SquashOfPlaces{4, 6});
    CHECK(squash.update({}, beginning + 120ms, 0.1));
    CHECK(squash.decibels() == SquashOfPlaces{2, 3});
}

TEST_CASE("without a delay each picture shows the newest squashing, and says whether that is a change")
{
    HeardSquash squash;
    CHECK(squash.update({5}, beginning, 0));
    CHECK_FALSE(squash.update({5}, beginning + 16ms, 0));
    CHECK(squash.update({}, beginning + 32ms, 0));
    CHECK(squash.decibels() == SquashOfPlaces{});
    CHECK_FALSE(squash.update({}, beginning + 48ms, 0));
}

TEST_CASE("after a change of the song, nothing of the one before is shown any more")
{
    HeardSquash squash;
    squash.update({5}, beginning, 0);
    squash.update({9}, beginning + 10ms, 0.1);
    squash.clear();
    CHECK(squash.decibels() == SquashOfPlaces{});
    CHECK_FALSE(squash.update({}, beginning + 200ms, 0));
    CHECK(squash.decibels() == SquashOfPlaces{});
}
