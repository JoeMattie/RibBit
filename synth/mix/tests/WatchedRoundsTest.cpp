#include "synth/mix/WatchedRounds.h"

#include <doctest/doctest.h>

#include <numeric>

using namespace iconsequence;

namespace {

float sumOf(const WatchedRound::Seen& round)
{
    return std::accumulate(round.loudness.begin(), round.loudness.end(), 0.0f);
}

} // namespace

TEST_CASE("a round keeps the loudest at each point, until the song comes to that point again")
{
    WatchedRound round;
    CHECK(round.look() == WatchedRound::Seen{});
    constexpr double point = 1.0 / WatchedRound::pointCount;
    round.show(0.1 * point, 0.5, 0.25f);
    round.show(0.5 * point, 0.5, 0.75f);
    round.show(0.9 * point, 0.5, 0.5f);
    CHECK(round.look().loudness[0] == 0.75f);
    round.show(-0.5 * point, 0.5, 0.5f); // Just before the beat, in the next round.
    CHECK(round.look().loudness[47] == 0.5f);
    CHECK(round.look().share.value() == doctest::Approx(1 - 0.5 * point));
    CHECK(round.look().seconds == 0.5f);
    CHECK(sumOf(round.look()) == 1.25f);
    round.show(7, 0.25, 0.125f);
    CHECK(round.look().share == 0.0f);
    CHECK(round.look().seconds == 0.25f);
    CHECK(sumOf(round.look()) == 0.625f);
}

TEST_CASE("while the song stands still, the sound of a round stays, and only the place in it goes")
{
    WatchedRound round;
    round.show(0.5, 1, 0.5f);
    round.standStill();
    CHECK_FALSE(round.look().share.has_value());
    CHECK(round.look().loudness[24] == 0.5f);
    round.show(0.5, 1, 0.25f); // Play begins at the same point.
    CHECK(round.look().loudness[24] == 0.25f);
    round.hit();
    round.hit();
    CHECK(round.look().hits == 2);
    round.clear();
    CHECK(round.look() == WatchedRound::Seen{});
}

TEST_CASE("only a pumper has a round to show while somebody looks, and what comes in its place takes its sound away")
{
    WatchedRounds rounds;
    CHECK(roundToShow(nullptr, 3, HeardPumper{}) == nullptr);
    CHECK(roundToShow(&rounds, 3, HeardPumper{}) == nullptr);
    rounds.watch(true);
    REQUIRE(roundToShow(&rounds, 3, HeardPumper{}) == &rounds.at(3));
    CHECK(roundToShow(&rounds, 3, HeardGate{}) == nullptr);
    rounds.at(3).show(0, 1, 0.5f);
    rounds.at(4).show(0, 1, 0.5f);
    rounds.watch(false);
    CHECK(roundToShow(&rounds, 3, HeardPumper{}) == nullptr);
    CHECK(sumOf(rounds.at(3).look()) == 0.5f); // It stays for the next look.
    CHECK(roundToShow(&rounds, 3, HeardEffect{}) == nullptr);
    CHECK(rounds.at(3).look() == WatchedRound::Seen{});
    CHECK(sumOf(rounds.at(4).look()) == 0.5f);
    rounds.clear();
    CHECK(rounds.at(4).look() == WatchedRound::Seen{});
}
