#include "core/model/Song.h"

#include <doctest/doctest.h>

using namespace iconsequence;

TEST_CASE("a new song is sound and has something to play")
{
    const Song song = makeNewSong();
    CHECK(findProblem(song) == std::nullopt);
    CHECK(song.order.size() == 1);
    CHECK(song.findPattern(song.order[0]) != nullptr);
}

TEST_CASE("a song that plays a missing pattern is not sound")
{
    Song song = makeNewSong();
    song.order.push_back(PatternId{7});
    CHECK(findProblem(song) != std::nullopt);
}

TEST_CASE("the earliest pattern break decides how many steps play")
{
    Pattern pattern;
    CHECK(playedStepCount(pattern) == 32);
    pattern.at({.track = 2, .step = 20}) = PatternBreak{};
    pattern.at({.track = 6, .step = 11}) = PatternBreak{};
    CHECK(playedStepCount(pattern) == 11);
    pattern.at({.track = 0, .step = 0}) = PatternBreak{};
    CHECK(playedStepCount(pattern) == 0);
}
