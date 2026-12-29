#include "synth/mix/FilterFollower.h"

#include "synth/mix/Headroom.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr float silence = -1000;

int framesIn(double seconds)
{
    return static_cast<int>(std::lround(seconds * sampleRate));
}

FilterFollower at(int percent, double rate = sampleRate)
{
    FilterFollower follower(rate, fullLevel);
    follower.follow({static_cast<float>(percent)});
    follower.arrive();
    return follower;
}

/// Where it has got to after a steady sound of so many decibels.
float after(FilterFollower& follower, double seconds, float decibels, double rate = sampleRate)
{
    const float level = decibels == silence ? 0.0f : fullLevel * std::pow(10.0f, decibels / 20);
    float octaves = 0;
    for (int frame = 0; frame < static_cast<int>(std::lround(seconds * rate)); ++frame)
        octaves = follower.next(level);
    return octaves;
}

} // namespace

TEST_CASE("Follow opens by 5 octaves at -6 dB, evenly less down to -40 dB, and below 0% it closes as far")
{
    for (const int percent : {100, 50, -100}) {
        CAPTURE(percent);
        const auto octavesAt = [&](float decibels) {
            FilterFollower follower = at(percent);
            return after(follower, 0.2, decibels);
        };
        const float most = 5 * static_cast<float>(percent) / 100;
        CHECK(octavesAt(silence) == 0);
        CHECK(octavesAt(-60) == 0);
        CHECK(octavesAt(-40.1f) == 0);
        CHECK(octavesAt(-31.5f) == doctest::Approx(most / 4).epsilon(0.001));
        CHECK(octavesAt(-23) == doctest::Approx(most / 2).epsilon(0.001));
        CHECK(octavesAt(-6) == doctest::Approx(most).epsilon(0.001));
        CHECK(octavesAt(12) == doctest::Approx(most).epsilon(0.001));
    }
}

TEST_CASE("Follow opens at once and closes softly, at every sample rate")
{
    for (const double rate : {44100.0, 48000.0, 96000.0}) {
        CAPTURE(rate);
        FilterFollower follower = at(100, rate);
        CHECK(after(follower, 0.005, 0, rate) == doctest::Approx(5 * 0.632).epsilon(0.01));
        CHECK(after(follower, 0.01, 0, rate) > 4.7f);
        after(follower, 0.1, 0, rate);
        CHECK(after(follower, 0.01, silence, rate) > 4.9f); // It goes by the loudest of the last 12 ms.
        CHECK(after(follower, 0.152, silence, rate) == doctest::Approx(5 * 0.368).epsilon(0.02));
        CHECK_FALSE(follower.isAtRest());
        CHECK(after(follower, 2, silence, rate) == 0);
        CHECK(follower.isAtRest());
    }
}

TEST_CASE("the first sound after a rest opens the filter as the very first one did")
{
    FilterFollower follower = at(100);
    std::vector<float> first, again;
    const auto play = [&](std::vector<float>& octaves) {
        for (int frame = 0; frame < framesIn(0.05); ++frame)
            octaves.push_back(follower.next(0.1f));
    };
    play(first);
    SUBCASE("a pause") { after(follower, 2, silence); }
    SUBCASE("nobody has heard it") { follower.rest(); }
    SUBCASE("Follow was at 0% for a while")
    {
        follower.follow({0});
        after(follower, 0.05, 0);
        CHECK_FALSE(follower.isUsed());
        follower.follow({100});
        follower.arrive();
    }
    play(again);
    CHECK(first == again);
}

TEST_CASE("Follow gets to a new amount without a jump, and a wrong one stays within its range")
{
    FilterFollower follower = at(-100);
    float before = after(follower, 0.2, 0);
    follower.follow({100});
    float steepest = 0;
    for (int frame = 0; frame < framesIn(0.03); ++frame) {
        const float now = follower.next(fullLevel);
        steepest = std::max(steepest, std::abs(now - before));
        before = now;
    }
    CHECK(before == doctest::Approx(5).epsilon(0.001));
    CHECK(steepest < 0.011f); // 10 octaves in 20 ms.
    follower.follow({4000});
    CHECK(after(follower, 0.1, 0) == doctest::Approx(5).epsilon(0.001));
}

TEST_CASE("a sound that is turned down with all the others opens the filter as far as before")
{
    FilterFollower follower = at(100), other = at(100);
    const float before = after(follower, 0.2, -20);
    after(other, 0.2, -20);
    follower.turnDown(0.25f);
    CHECK(follower.next(0.25f * fullLevel * 0.1f) == doctest::Approx(before).epsilon(0.001));
    CHECK(after(follower, 0.5, -20 - 12.0412f) == doctest::Approx(before).epsilon(0.001));
    CHECK(after(other, 0.5, -20 - 12.0412f) < 0.7f * before);
}
