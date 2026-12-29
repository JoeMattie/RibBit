#include "synth/mix/WatchedSound.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {

/// Adds frames that count up from `first` on the left side, and down on the right one.
void addCounting(WatchedSound& watched, int first, int count)
{
    std::vector<float> left;
    std::vector<float> right;
    for (int number = first; number < first + count; ++number) {
        left.push_back(static_cast<float>(number));
        right.push_back(static_cast<float>(-number));
    }
    watched.add(left, right);
}

struct Copy {
    explicit Copy(const WatchedSound& watched, std::size_t frames = WatchedSound::mostFrames)
        : left(frames, 99), right(left)
    {
        watched.copyNewest({left, right});
    }

    std::vector<float> left;
    std::vector<float> right;
};

} // namespace

TEST_CASE("the newest sound of the watched EQ comes last, also when the memory has begun anew many times")
{
    WatchedSound watched;
    watched.watch(3);
    constexpr int blocks = 3000;
    constexpr int framesInBlock = 77;
    for (int block = 0; block < blocks; ++block)
        addCounting(watched, 1 + block * framesInBlock, framesInBlock);
    constexpr int all = blocks * framesInBlock;
    CHECK(watched.framesHeard() == all);

    const Copy copy(watched);
    bool isInOrder = true;
    for (std::size_t frame = 0; frame < copy.left.size(); ++frame) {
        const auto expected = static_cast<float>(all - static_cast<int>(copy.left.size() - frame) + 1);
        isInOrder = isInOrder && copy.left[frame] == expected && copy.right[frame] == -expected;
    }
    CHECK(isInOrder);
}

TEST_CASE("what was heard before an EQ is watched does not show")
{
    WatchedSound watched;
    watched.watch(3);
    addCounting(watched, 1, 5000);
    watched.watch(4);
    CHECK(Copy(watched, 3).left == std::vector<float>{0, 0, 0});
    addCounting(watched, 7, 2);
    CHECK(Copy(watched, 3).left == std::vector<float>{0, 7, 8});
    CHECK(Copy(watched, 3).right == std::vector<float>{0, -7, -8});
}

TEST_CASE("one EQ is watched at a time, and none at first")
{
    WatchedSound watched;
    CHECK_FALSE(watched.isWatched(0));
    watched.watch(0);
    CHECK(watched.isWatched(0));
    CHECK_FALSE(watched.isWatched(1));
    watched.watch(1);
    CHECK_FALSE(watched.isWatched(0));
    watched.watch(std::nullopt);
    CHECK_FALSE(watched.isWatched(1));
}

TEST_CASE("the large view and the pedal of the same EQ both get its sound, and a pedal beside it gets its own")
{
    WatchedSounds sounds;
    CHECK_FALSE(sounds.watchersOf(3).isWatched());
    const std::vector<float> two(2), five(5);
    sounds.inLargeView.watch(3);
    sounds.onPedal(3).watch(3);
    sounds.onPedal(4).watch(4);
    sounds.watchersOf(3).add(two, two);
    sounds.watchersOf(4).add(five, five);
    CHECK(sounds.inLargeView.framesHeard() == 2);
    CHECK(sounds.onPedal(3).framesHeard() == 2);
    CHECK(sounds.onPedal(4).framesHeard() == 5);
}

TEST_CASE("the first pedal of each rack gets the sound of its own rack")
{
    WatchedSounds sounds;
    for (const Rack rack : allRacks) {
        CAPTURE(static_cast<int>(rack));
        const int first = firstPlaceOf(rack);
        sounds.onPedal(0).watch(first);
        for (const Rack other : allRacks)
            CHECK(sounds.watchersOf(static_cast<std::size_t>(firstPlaceOf(other))).isWatched() == (other == rack));
    }
}
