#include "../controls/Rig.h"
#include "mixer/FrogMouth.h"

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::FrogMouth;

namespace {
constexpr auto untilNextPicture = 50ms;

// The frog of an EQ through which drums go, each with a level of its own that falls as in HeardTones.
struct Frog {
    void hear(float level) { loudest = std::max(loudest, level); }

    void look()
    {
        now += untilNextPicture;
        const bool wasOpen = std::exchange(isOpen, mouth.update(loudest, now));
        if (isOpen && !wasOpen)
            openings.push_back(now);
        if (!isOpen && wasOpen)
            shortest = std::min(shortest, now - openings.back());
        loudest = std::max(mixer::HeardTones::bottom, loudest - 2);
    }

    // One drum after the other, always so many pictures apart.
    void play(int drums, int pictures, float level = -10)
    {
        for (int drum = 0; drum < drums; ++drum) {
            hear(level);
            for (int picture = 0; picture < pictures; ++picture)
                look();
        }
    }

    FrogMouth mouth;
    FrogMouth::Clock::time_point now{};
    FrogMouth::Clock::duration shortest = 1h;
    std::vector<FrogMouth::Clock::time_point> openings;
    float loudest = mixer::HeardTones::bottom;
    bool isOpen = false;
};
} // namespace

TEST_CASE("the frog opens its mouth on each beat, for at least 0.12 seconds")
{
    Frog frog;
    frog.play(8, 10); // Two in a second.
    CHECK(frog.openings.size() == 8);
    CHECK_FALSE(frog.isOpen);
    CHECK(frog.shortest >= 120ms);
}

TEST_CASE("the mouth stays open between beats that come faster than three times a second")
{
    for (const int pictures : {3, 5, 6}) {
        CAPTURE(pictures);
        Frog frog;
        frog.play(20, pictures);
        CHECK(frog.isOpen);
        CHECK(frog.openings.size() <= 2);
        CHECK(frog.shortest >= 120ms);
        for (int picture = 0; picture < 10; ++picture)
            frog.look();
        CHECK_FALSE(frog.isOpen);
    }
}

TEST_CASE("the mouth never opens more than three times a second, however the beats come")
{
    Frog frog;
    int pictures = 2;
    for (int drum = 0; drum < 200; ++drum) {
        frog.play(1, pictures);
        pictures = 2 + (pictures * 5 + 3) % 11;
    }
    REQUIRE(frog.openings.size() > 10);
    for (size_t next = 1; next < frog.openings.size(); ++next)
        CHECK(frog.openings[next] - frog.openings[next - 1] >= 333ms);
    CHECK(frog.shortest >= 120ms);
}

TEST_CASE("a held tone and a soft note between loud beats leave the mouth shut")
{
    Frog frog;
    frog.play(1, 10);
    const auto before = frog.openings.size();
    SUBCASE("held")
    {
        frog.play(1, 1); // It begins with a beat.
        const auto afterBeat = frog.openings.size();
        frog.play(60, 1);
        CHECK(frog.openings.size() == afterBeat);
        CHECK_FALSE(frog.isOpen);
    }
    SUBCASE("soft")
    {
        frog.loudest = -50;
        frog.look();
        frog.play(1, 10, -25);
        CHECK(frog.openings.size() == before);
    }
    SUBCASE("loud after some seconds of soft ones")
    {
        frog.play(12, 10, -25);
        CHECK(frog.openings.size() > before);
    }
}
