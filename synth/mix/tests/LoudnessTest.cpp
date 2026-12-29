#include "synth/mix/Loudness.h"

#include <doctest/doctest.h>

#include <cmath>
#include <initializer_list>
#include <limits>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int remembered = 576; // 12 ms.

void add(Loudness& loudness, float level, int frames = 1)
{
    for (int frame = 0; frame < frames; ++frame)
        loudness.add(level);
}

} // namespace

TEST_CASE("a sound is as loud as the loudest sample of the last 12 ms, against the level that counts as 0 dB")
{
    Loudness loudness{sampleRate, 0.5f};
    CHECK(loudness.isNothing());
    CHECK(loudness.decibels() < -1000);
    add(loudness, 0.5f);
    CHECK(loudness.decibels() == doctest::Approx(0));
    CHECK(loudness.share() == doctest::Approx(1));
    add(loudness, 0.05f, remembered / 2);
    CHECK(loudness.decibels() == doctest::Approx(0));
    add(loudness, 0.05f, remembered);
    CHECK(loudness.decibels() == doctest::Approx(-20));
    CHECK_FALSE(loudness.isNothing());
    add(loudness, 0, 2 * remembered);
    CHECK(loudness.isNothing());
    CHECK(loudness.decibels() < -1000);
}

TEST_CASE("a broken sample counts as silence, and what comes after it counts as usual")
{
    for (const float broken : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        Loudness loudness{sampleRate, 1};
        add(loudness, broken);
        CHECK(loudness.isNothing());
        add(loudness, 0.1f);
        CHECK(loudness.decibels() == doctest::Approx(-20));
    }
}

TEST_CASE("a sound that is turned down as a whole counts as loud as before, and forget() leaves only that")
{
    Loudness loudness{sampleRate, 1};
    add(loudness, 0.5f);
    loudness.turnDown(0.1f);
    add(loudness, 0);
    CHECK(loudness.share() == doctest::Approx(0.5));
    loudness.forget();
    CHECK(loudness.isNothing());
    add(loudness, 0.1f);
    CHECK(loudness.decibels() == doctest::Approx(0));
}
