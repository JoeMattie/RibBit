#include "synth/mix/Duck.h"

#include "synth/mix/DelayEffect.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/ReverbEffect.h"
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

/// What a Duck leaves of each frame of the effect while this is played.
Levels leftBy(Duck& duck, const Levels& played)
{
    Levels left(played.size());
    const std::size_t before = allocationsOnThisThread();
    for (std::size_t frame = 0; frame < left.size(); ++frame)
        left[frame] = duck.next(played, frame);
    CHECK(allocationsOnThisThread() == before);
    return left;
}

/// What an effect with Duck adds when this is played into it, in blocks of this size.
template <typename Sound, typename Settings>
Levels addedBy(const Settings& settings, const Levels& played, int blockFrames)
{
    Sound effect{sampleRate};
    Levels in = played, left(played.size()), right(played.size());
    const StereoBlock out{left, right};
    for (int start = 0; start < out.frames(); start += blockFrames) {
        const StereoBlock to = out.part(start, std::min(blockFrames, out.frames() - start));
        const auto now = std::span(in).subspan(static_cast<std::size_t>(start), to.left.size());
        effect.follow(asHeard(settings), step);
        effect.addTo(to, {now, now}, now);
    }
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
            CHECK(duck.next({}, 0) == left.back());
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

TEST_CASE("with Duck, a delay and a reverb give the same samples for blocks of any size")
{
    const Levels played = joined({tone(step, 0.2f), tone(2 * step, 0), tone(step, 0.05f)});
    const Delay delay{.left = EchoSteps{1}, .duck = DuckAmount{70}};
    const Reverb reverb{.duck = DuckAmount{70}};
    const Levels echoes = addedBy<DelayEffect>(delay, played, 512);
    const Levels room = addedBy<ReverbEffect>(reverb, played, 512);
    CHECK(echoes != addedBy<DelayEffect>(Delay{.left = EchoSteps{1}}, played, 512));
    CHECK(room != addedBy<ReverbEffect>(Reverb{}, played, 512));
    for (const int frames : {1, 7, 100, 4 * step}) {
        CHECK(addedBy<DelayEffect>(delay, played, frames) == echoes);
        CHECK(addedBy<ReverbEffect>(reverb, played, frames) == room);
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
}
