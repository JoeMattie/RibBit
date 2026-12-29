#include "synth/mix/RecentSound.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int endFrames = 240;

/// Two tones that are not in tune with the samples, and another phase on the other side.
float wave(double pitch, int frame, double phase = 0)
{
    const double turn = 2 * std::numbers::pi * pitch * frame / sampleRate + phase;
    return 0.2f * static_cast<float>(std::sin(turn) + 0.4 * std::sin(3 * turn));
}

} // namespace

TEST_CASE("a sound that has stopped goes on as a wave does, on both sides")
{
    for (const double pitch : {55.0, 261.6, 1046.5}) {
        CAPTURE(pitch);
        RecentSound recent{sampleRate};
        std::vector<float> left(100), right(100);
        int played = 0;
        for (; played < 5000; played += 100) {
            for (int frame = 0; frame < 100; ++frame) {
                left[static_cast<std::size_t>(frame)] = wave(pitch, played + frame);
                right[static_cast<std::size_t>(frame)] = wave(pitch, played + frame, 1);
            }
            recent.take({left, right});
        }
        CHECK_FALSE(recent.isSilent());
        std::vector<float> leftEnd(endFrames), rightEnd(endFrames);
        recent.goOn({leftEnd, rightEnd});
        float furthest = 0;
        for (int frame = 0; frame < endFrames; ++frame) {
            const auto index = static_cast<std::size_t>(frame);
            furthest = std::max({furthest, std::abs(leftEnd[index] - wave(pitch, played + frame)),
                std::abs(rightEnd[index] - wave(pitch, played + frame, 1))});
        }
        CHECK(furthest < 0.03f);
    }
}

TEST_CASE("nothing goes on after silence")
{
    RecentSound recent{sampleRate};
    std::vector<float> side(5000, 0.5f), end(endFrames, 1.0f), otherEnd(endFrames, 1.0f);
    CHECK(recent.isSilent());
    recent.take({side, side});
    std::ranges::fill(side, 0.0f);
    recent.take(StereoBlock{side, side}.part(0, 1000));
    CHECK(recent.isSilent());
    recent.goOn({end, otherEnd});
    CHECK(loudestSample(end) == 0);
    CHECK(loudestSample(otherEnd) == 0);
}
