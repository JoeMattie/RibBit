#include "../TimeGoesBy.h"
#include "app.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr double sampleRate = 48000;

float loudestOfOneSecond(LiveEngine& engine)
{
    std::vector<float> left(static_cast<std::size_t>(sampleRate)), right(left.size());
    engine.process(left.data(), right.data(), static_cast<int>(left.size()));
    return *std::ranges::max_element(left);
}
} // namespace

TEST_CASE("what nobody has heard yet is worked out on a thread of its own, and only when it is needed")
{
    constexpr int longestWait = 10'000, pause = 20;
    Song song = songWithFourPatterns();
    song.patterns[0].at({0, 0}) = Note{};
    LiveEngine engine;
    engine.setSong(std::make_shared<const Song>(song));
    engine.keepSound();
    engine.prepare(sampleRate, 512);
    std::optional<SoundAheadThread> ahead{std::in_place, engine};
    engine.playSoundBackwards();
    engine.setOptions({.loopPattern = true});
    engine.play({0, stepCount - 1});
    bool isHeard = false;
    for (int waited = 0; waited < longestWait && !isHeard; waited += pause) {
        isHeard = loudestOfOneSecond(engine) > 0;
        waitInRealTime(pause);
    }
    CHECK(isHeard);

    ahead.reset(); // It ends although there may be more to do.
    CHECK_FALSE(engine.workOutSound());
}
