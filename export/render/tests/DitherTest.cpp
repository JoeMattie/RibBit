#include "export/render/Dither.h"

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

using namespace iconsequence;

TEST_CASE("dithered samples are at most one and a half steps off")
{
    DitherTo16Bits dither;
    for (int i = -30000; i < 30000; ++i) {
        const float sample = (static_cast<float>(i) + 0.37f) / 32768.0f;
        CHECK_LE(std::abs(dither.round(sample) - sample * 32768.0f), 1.5f);
    }
}

TEST_CASE("full scale does not wrap round")
{
    DitherTo16Bits dither;
    for (int i = 0; i < 1000; ++i) {
        CHECK(dither.round(1.0f) >= 32766);
        CHECK(dither.round(-1.0f) <= -32767);
    }
}

TEST_CASE("a level between two steps is right on average")
{
    // Plain rounding would turn this into silence.
    for (const float level : {0.2f, -0.35f, 100.45f}) {
        DitherTo16Bits dither;
        double sum = 0;
        constexpr int count = 200000;
        for (int i = 0; i < count; ++i)
            sum += dither.round(level / 32768.0f);
        CHECK(sum / count == doctest::Approx(level).epsilon(0.02));
    }
}

TEST_CASE("the noise is always the same, and silence has none")
{
    DitherTo16Bits first;
    DitherTo16Bits second;
    for (int i = 0; i < 1000; ++i) {
        CHECK(first.round(0.3f) == second.round(0.3f));
        CHECK(first.round(0.0f) == 0);
    }
    DitherTo16Bits other;
    // The numbers themselves, so that a file from Windows can be compared with one from a Mac.
    std::vector<int> rounded;
    for (int i = 0; i < 6; ++i)
        rounded.push_back(other.round(1000.0f / 32768.0f));
    CHECK(rounded == std::vector{1001, 1000, 999, 1001, 1000, 1000});
}
