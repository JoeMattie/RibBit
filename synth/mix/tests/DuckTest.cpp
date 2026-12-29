#include "synth/mix/Duck.h"

#include "synth/mix/Headroom.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <numbers>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int step = 6000; // At 120 beats per minute.
constexpr int second = 48000;

using Levels = std::vector<float>;

/// How loud each frame of a low tone is, or of silence.
Levels tone(int frames, float level)
{
    Levels levels;
    for (int frame = 0; frame < frames; ++frame)
        levels.push_back(
            level * static_cast<float>(std::abs(std::sin(2 * std::numbers::pi * 60 * frame / sampleRate))));
    return levels;
}

Levels joined(std::initializer_list<Levels> parts)
{
    Levels all;
    for (const Levels& part : parts)
        all.insert(all.end(), part.begin(), part.end());
    return all;
}

Duck duckAt(float percent)
{
    Duck duck{sampleRate};
    duck.follow({percent}, true);
    return duck;
}

/// What a Duck leaves of a steady sound of the effect while this is played.
Levels leftBy(Duck& duck, const Levels& played, int blockFrames = 128)
{
    Levels left(played.size(), 1.0f), right(played.size(), -1.0f);
    const StereoBlock all{left, right};
    const std::size_t before = allocationsOnThisThread();
    for (int start = 0; start < all.frames(); start += blockFrames) {
        const StereoBlock block = all.part(start, std::min(blockFrames, all.frames() - start));
        duck.holdBack(block, std::span(played).subspan(static_cast<std::size_t>(start), block.left.size()));
    }
    CHECK(allocationsOnThisThread() == before);
    CHECK(std::ranges::equal(left, right, [](float one, float other) { return one == -other; }));
    return left;
}

float at(const Levels& levels, int frame)
{
    return levels.at(static_cast<std::size_t>(frame));
}

float loudestFrom(const Levels& levels, int frame)
{
    return *std::max_element(levels.begin() + frame, levels.end());
}

} // namespace

TEST_CASE("while somebody plays, Duck takes its share away, however loud that is")
{
    for (const float level : {4.0f, 1.0f, 0.1f, 0.01f})
        for (const float percent : {25.0f, 50.0f, 100.0f}) {
            CAPTURE(level);
            CAPTURE(percent);
            Duck duck = duckAt(percent);
            const Levels left = leftBy(duck, tone(3 * second, level * fullLevel));
            CHECK(at(left, second / 20) == doctest::Approx(1 - percent / 100).epsilon(0.02));
            CHECK(loudestFrom(left, second / 10) < 1 - percent / 100 + 0.001f);
            CHECK(duck.gain() == doctest::Approx(1 - percent / 100).epsilon(0.001));
        }
}

TEST_CASE("after a short note, the first echo is heard at 3 steps, and in a rest of one step it stays down")
{
    Duck duck = duckAt(100);
    const int note = step / 2;
    const Levels left = leftBy(duck, joined({tone(note, 0.2f), tone(3 * second, 0)}));
    CHECK(at(left, note + step) < 0.5f);
    CHECK(at(left, 3 * step) > 0.65f); // Less than 4 dB below where it belongs.
    CHECK(at(left, second) > 0.98f);
    CHECK(left.back() == 1);
    CHECK(duck.isAtRest());
}

TEST_CASE("a note that gets quieter while it is held still counts, and its long end does not")
{
    Duck duck = duckAt(100);
    const Levels left = leftBy(duck, joined({tone(second, 0.2f), tone(second, 0.06f), tone(second, 0.002f)}));
    CHECK(at(left, 2 * second - 1) < 0.001f);
    CHECK(left.back() > 0.9f);
}

TEST_CASE("quiet notes after loud ones hold the echoes back again a few seconds later")
{
    Duck duck = duckAt(100);
    const Levels left = leftBy(duck, joined({tone(second, 0.3f), tone(10 * second, 0.01f)}));
    CHECK(at(left, 2 * second) > 0.5f);
    CHECK(left.back() < 0.001f);
}

TEST_CASE("Duck gives the same samples for blocks of any size")
{
    const Levels played = joined({tone(step, 0.2f), tone(step, 0), tone(step, 0.05f)});
    Duck one = duckAt(70);
    const Levels expected = leftBy(one, played, 512);
    for (const int frames : {1, 7, 128, 3 * step}) {
        Duck other = duckAt(70);
        CHECK(leftBy(other, played, frames) == expected);
    }
}

TEST_CASE("Duck moves to another setting without a jump, and at 0% it has nothing to do")
{
    CHECK(duckAt(0).isOff());
    Duck duck = duckAt(100);
    const Levels played = tone(step, 0.2f);
    leftBy(duck, played);
    duck.follow({0}, false);
    CHECK_FALSE(duck.isOff());
    const Levels left = leftBy(duck, played);
    CHECK(at(left, 0) < 0.01f);
    for (std::size_t frame = 1; frame < left.size(); ++frame)
        REQUIRE(std::abs(left[frame] - left[frame - 1]) < 0.002f);
    CHECK(left.back() == 1);
    CHECK(duck.isOff());
    CHECK(duck.gain() == 1);
}
