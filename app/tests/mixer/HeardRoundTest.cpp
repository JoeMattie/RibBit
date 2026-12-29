#include "mixer/HeardRound.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::HeardRound;

namespace {
const HeardRound::Clock::time_point beginning{};
constexpr bool showsPlace = true;

// One point is loud, and the song is there.
WatchedRound::Seen at(int point, float loudness, float seconds = 0.5f)
{
    WatchedRound::Seen round{.share = (static_cast<float>(point) + 0.5f) / WatchedRound::pointCount, .seconds = seconds};
    round.loudness[static_cast<size_t>(point)] = loudness;
    return round;
}
} // namespace

TEST_CASE("the round of a pumper is shown when it is heard, and not when it is worked out")
{
    HeardRound round;
    round.update(at(4, 0.5f), beginning, 0.1);
    round.update(at(8, 0.5f), beginning + 50ms, 0.1);
    CHECK(round.picture(showsPlace) == HeardRound::Picture{});
    round.update(at(12, 0.5f), beginning + 100ms, 0.1);
    CHECK(round.picture(showsPlace).loudness[4] == 1);
    CHECK(round.picture(showsPlace).share == at(4, 0).share);
    CHECK_FALSE(round.picture(false).share.has_value());
    CHECK(round.picture(false).loudness[4] == 1);
    round.update(at(12, 0.5f), beginning + 150ms, 0.1);
    CHECK(round.picture(showsPlace).loudness[4] == 0);
    CHECK(round.picture(showsPlace).loudness[8] == 1);

    round.clear();
    CHECK(round.picture(showsPlace) == HeardRound::Picture{});
    round.update({}, beginning + 1s, 0);
    CHECK(round.picture(showsPlace) == HeardRound::Picture{}); // Nor anything that was still on its way.
}

TEST_CASE("the loudest point of the last three rounds fills the height, and next to nothing does not")
{
    HeardRound round;
    auto now = beginning;
    const auto play = [&](float loudness) { // One round.
        for (const int point : {0, 20, 40})
            round.update(at(point, loudness), now += 150ms, 0);
        return round.picture(showsPlace).loudness[40];
    };
    CHECK(play(0.8f) == 1);
    CHECK(play(0.2f) == doctest::Approx(0.25));
    CHECK(play(0.2f) == doctest::Approx(0.25));
    CHECK(play(0.2f) == 1);
    for (int silence = 0; silence < 4; ++silence)
        play(0);
    CHECK(play(0.00001f) < 0.2f);
}

TEST_CASE("each note of the track that a pumper listens to flashes when it is heard, and what came before is none")
{
    HeardRound round;
    round.update({.hits = 7}, beginning, 0);
    CHECK(round.lightOfHit(beginning) == 0);
    const auto hit = beginning + 1100ms;
    round.update({.hits = 8}, beginning + 1s, 0.1);
    CHECK(round.lightOfHit(beginning + 1s) == 0);
    round.update({.hits = 8}, hit, 0.1);
    CHECK(round.lightOfHit(hit) == 1);
    CHECK(round.lightOfHit(hit + 334ms) == 1);
    CHECK(round.lightOfHit(hit + 409ms) == doctest::Approx(0.5));
    CHECK(round.lightOfHit(hit + 484ms) == 0);

    round.update({.hits = 0}, beginning + 5s, 0); // Another song.
    CHECK(round.lightOfHit(beginning + 5s) == 0);
    round.update({.hits = 2}, beginning + 6s, 0); // Two since the last look are one flash.
    CHECK(round.lightOfHit(beginning + 6s) == 1);
    round.clear();
    CHECK(round.lightOfHit(beginning + 6s) == 0);
}

TEST_CASE("a flash is there also in a short round, and notes faster than three times a second make one long light")
{
    HeardRound round;
    round.update(at(0, 0.5f, 0.2f), beginning, 0);
    for (std::uint32_t look = 1; look <= 40; ++look) {
        auto next = at(static_cast<int>(look % 48), 0.5f, 0.2f);
        next.hits = 1 + look / 5; // Each quarter of a second.
        round.update(next, beginning + look * 50ms, 0);
        CAPTURE(look);
        if (look > 5)
            CHECK(round.lightOfHit(beginning + look * 50ms) == 1);
    }
    CHECK(round.lightOfHit(beginning + 3s) == 0);
}

TEST_CASE("however uneven the notes come, the light of the drum goes up at most three times in any second")
{
    HeardRound round;
    round.update({}, beginning, 0);
    const std::vector<std::chrono::milliseconds> notes{100ms, 225ms, 725ms, 850ms};
    std::vector<std::chrono::milliseconds> timesOfRise;
    float before = 0;
    bool wentUp = false;
    for (auto time = 10ms; time <= 2s; time += 5ms) {
        const auto count = std::ranges::count_if(notes, [&](auto note) { return note <= time; });
        round.update({.hits = static_cast<std::uint32_t>(count)}, beginning + time, 0);
        const float light = round.lightOfHit(beginning + time);
        if (light > before && !wentUp)
            timesOfRise.push_back(time);
        wentUp = light > before;
        before = light;
    }
    CHECK(timesOfRise == std::vector{notes[0], notes[2]});
    CHECK(before == 0);
}

TEST_CASE("rounds shorter than a third of a second have no place, and are drawn anew three times a second at most")
{
    HeardRound round;
    int changes = 0;
    auto before = round.picture(showsPlace);
    for (int look = 0; look < 40; ++look) { // Two seconds.
        round.update(at(look % 48, 0.5f, 0.3f), beginning + look * 50ms, 0);
        const auto now = round.picture(showsPlace);
        CHECK_FALSE(now.share.has_value());
        changes += now != before ? 1 : 0;
        before = now;
    }
    CHECK(changes == 6);
}
