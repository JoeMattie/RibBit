#include "mixer/HeardRound.h"

#include <doctest/doctest.h>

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
    const auto play = [&](float loudness) { // One round, in two looks.
        round.update(at(0, loudness), now += 250ms, 0);
        round.update(at(30, loudness), now += 250ms, 0);
        return round.picture(showsPlace).loudness[30];
    };
    CHECK(play(0.8f) == 1);
    CHECK(play(0.2f) == doctest::Approx(0.25));
    CHECK(play(0.2f) == doctest::Approx(0.25));
    CHECK(play(0.2f) == 1);
    for (int silence = 0; silence < 4; ++silence)
        play(0);
    CHECK(play(0.00001f) < 0.2f);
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
