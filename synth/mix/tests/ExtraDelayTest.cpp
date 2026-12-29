#include "synth/mix/ExtraDelay.h"

#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numbers>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int longest = 576;
constexpr int moveFrames = 960; // 20 ms.

using Sound = std::vector<float>;

Sound tone(int frames)
{
    Sound sound;
    for (int frame = 0; frame < frames; ++frame)
        sound.push_back(0.5f * static_cast<float>(std::sin(2 * std::numbers::pi * 440 * frame / sampleRate + 0.1)));
    return sound;
}

/// What comes out on the left side. The right one gets half as much, and has to stay like that. `before` is called
/// before each block, with its first frame.
Sound through(ExtraDelay& delay, Sound left, const std::function<void(int)>& before = {}, int blockFrames = 128)
{
    Sound right = left;
    for (float& sample : right)
        sample /= 2;
    const StereoBlock all{left, right};
    for (int start = 0; start < all.frames(); start += blockFrames) {
        if (before)
            before(start);
        const std::size_t memory = allocationsOnThisThread();
        delay.letThrough(all.part(start, std::min(blockFrames, all.frames() - start)));
        CHECK(allocationsOnThisThread() == memory);
    }
    for (std::size_t frame = 0; frame < left.size(); ++frame)
        REQUIRE(right[frame] == doctest::Approx(left[frame] / 2));
    return left;
}

Sound late(Sound sound, int frames)
{
    sound.insert(sound.begin(), static_cast<std::size_t>(frames), 0);
    sound.resize(sound.size() - static_cast<std::size_t>(frames));
    return sound;
}

Sound from(int frame, const Sound& sound)
{
    return {sound.begin() + frame, sound.end()};
}

float steepest(const Sound& sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

} // namespace

TEST_CASE("a sound comes out exactly as late as it has to wait, with the same samples")
{
    for (const int frames : {0, 1, 144, longest})
        for (const int blockFrames : {1, 37, 2000}) {
            CAPTURE(frames);
            CAPTURE(blockFrames);
            ExtraDelay delay(sampleRate, longest);
            delay.waitFor(frames);
            CHECK((through(delay, tone(2000), {}, blockFrames) == late(tone(2000), frames)));
        }
}

TEST_CASE("it never waits longer than it has room for")
{
    ExtraDelay delay(sampleRate, longest);
    delay.waitFor(longest + 1);
    CHECK((through(delay, tone(2000)) == late(tone(2000), longest)));
    ExtraDelay none(sampleRate, longest);
    none.waitFor(-1);
    CHECK((through(none, tone(2000)) == tone(2000)));
}

TEST_CASE("another time to wait does not click, and is there exactly after 20 ms")
{
    for (const auto& [first, second] : std::vector<std::pair<int, int>>{{0, 144}, {144, 0}, {144, 288}, {longest, 1}}) {
        CAPTURE(first);
        CAPTURE(second);
        ExtraDelay delay(sampleRate, longest);
        delay.waitFor(first);
        constexpr int change = 1280;
        const Sound sound = through(delay, tone(6000), [&, to = second](int frame) {
            if (frame >= change)
                delay.waitFor(to);
        });
        CHECK(steepest(from(longest + 1, sound)) < 1.05f * steepest(tone(6000)));
        CHECK((from(change + moveFrames, sound) == from(change + moveFrames, late(tone(6000), second))));
    }
}

TEST_CASE("the last time that is wanted counts, also when it comes on the way to another one")
{
    ExtraDelay delay(sampleRate, longest);
    const Sound sound = through(delay, tone(6000), [&](int frame) {
        delay.waitFor(frame < 1280 ? 0 : frame < 1536 ? 144 : frame < 1792 ? 432 : 288);
    });
    CHECK(steepest(sound) < 1.05f * steepest(tone(6000)));
    CHECK((from(1280 + 2 * moveFrames, sound) == from(1280 + 2 * moveFrames, late(tone(6000), 288))));
}

TEST_CASE("blocks of any size give the same sound, also after a silence on the way to another time")
{
    constexpr int change = 1280;
    for (const int silence : {longest, longest + 1, longest + 30}) {
        CAPTURE(silence);
        Sound broken = tone(6000);
        std::fill_n(broken.begin() + change + 10, silence, 0.0f);
        const auto playWith = [&](int blockFrames) {
            ExtraDelay delay(sampleRate, longest);
            return through(
                delay, broken, [&](int frame) { delay.waitFor(frame < change ? 0 : 288); }, blockFrames);
        };
        const Sound whole = playWith(change);
        for (const int blockFrames : {1, 64, 128, 640})
            CHECK((playWith(blockFrames) == whole));
    }
}

TEST_CASE("while it is silent, another time counts at once")
{
    ExtraDelay delay(sampleRate, longest);
    CHECK(delay.isSilent());
    delay.waitFor(144);
    through(delay, tone(1000));
    CHECK_FALSE(delay.isSilent());
    through(delay, Sound(longest));
    CHECK_FALSE(delay.isSilent()); // One more could still come with the longest time.
    CHECK((through(delay, Sound(1)) == Sound(1)));
    CHECK(delay.isSilent());
    delay.waitFor(432);
    CHECK((through(delay, tone(2000)) == late(tone(2000), 432)));
}

TEST_CASE("one that begins in the middle of a sound goes on without a gap or a jump, and then moves to its time")
{
    for (const int frames : {0, 144, longest}) {
        CAPTURE(frames);
        ExtraDelay delay(sampleRate, longest);
        through(delay, tone(300));
        delay.waitFor(288);
        delay.beginInMidSound();
        delay.waitFor(frames);
        const Sound sound = through(delay, tone(6000));
        const Sound asLate = late(tone(6000), frames);
        CHECK(std::equal(sound.begin(), sound.begin() + frames, tone(6000).begin()));
        CHECK((from(frames + moveFrames, sound) == from(frames + moveFrames, asLate)));
        CHECK(steepest(sound) < 1.05f * steepest(tone(6000)));
    }
}

TEST_CASE("it has more to come only as long as something waits in it")
{
    ExtraDelay delay(sampleRate, longest);
    through(delay, tone(100));
    CHECK_FALSE(delay.isInUse());
    CHECK_FALSE(delay.hasMore());
    CHECK_FALSE(delay.isSilent());
    through(delay, Sound(longest + 1));
    delay.waitFor(144);
    CHECK(delay.isInUse());
    through(delay, tone(100));
    CHECK(delay.hasMore());
    through(delay, Sound(143));
    CHECK(delay.hasMore());
    through(delay, Sound(1));
    CHECK_FALSE(delay.hasMore());
}

TEST_CASE("what waits in it can be turned down or cleared")
{
    ExtraDelay delay(sampleRate, longest);
    delay.waitFor(144);
    through(delay, tone(1000));
    ExtraDelay quieter = delay, cleared = delay;
    quieter.turnDown(0.5f);
    cleared.clear();
    CHECK(cleared.isSilent());
    Sound expected = through(delay, Sound(300));
    for (float& sample : expected)
        sample /= 2;
    CHECK((through(quieter, Sound(300)) == expected));
    CHECK((through(cleared, Sound(300)) == Sound(300)));
}
