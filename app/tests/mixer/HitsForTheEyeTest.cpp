// How the hits of a song look on a pedal, such as on the flaps of a tube drive, and that nothing flashes.

#include "mixer/HitsForTheEye.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>

using namespace iconsequence;
using mixer::HitsForTheEye;

namespace {
constexpr int milliseconds = 10; // Between two pictures.

struct FlapsRig {
    // For so long, a sound of this loudness goes into the first place.
    void hear(float loudness, int forMilliseconds = milliseconds)
    {
        for (int time = 0; time < forMilliseconds; time += milliseconds) {
            now += std::chrono::milliseconds{milliseconds};
            flaps.follow({loudness}, now);
            narrowest = std::min(narrowest, share());
        }
    }
    void hit(float loudness = 0.5f) { hear(loudness); }
    float share() const { return flaps.shares()[0]; }

    // How far the flaps shut between two sounds that follow each other all the time, each for so many milliseconds.
    float narrowestWith(float loud, int long1, float soft, int long2)
    {
        for (int round = 0; round < 20; ++round) {
            hear(loud, long1);
            CHECK(share() == 1);
            hear(soft, long2);
            if (round < 5)
                narrowest = 1;
        }
        return narrowest;
    }
    float narrowestWithHitsEvery(int apart) { return narrowestWith(0.5f, milliseconds, 0, apart - milliseconds); }

    HitsForTheEye flaps;
    HitsForTheEye::Clock::time_point now{};
    float narrowest = 1;
};
} // namespace

TEST_CASE("a hit opens the flaps at once, they stay for a moment, and 0.3 seconds after it they are shut")
{
    FlapsRig rig;
    rig.hear(0, 500);
    CHECK(rig.share() == 0);
    rig.hit();
    CHECK(rig.share() == 1);
    rig.hear(0, 100);
    CHECK(rig.share() == 1);
    rig.hear(0, 100);
    CHECK(rig.share() == doctest::Approx(0.5));
    rig.hear(0, 100);
    CHECK(rig.share() == 0);
}

TEST_CASE("the flaps shut between hits, and stay open while these come faster than 3 times a second")
{
    CHECK(FlapsRig{}.narrowestWithHitsEvery(500) == 0);
    CHECK(FlapsRig{}.narrowestWithHitsEvery(340) == 0);
    for (const int apart : {330, 250, 120, 50}) {
        CAPTURE(apart);
        CHECK(FlapsRig{}.narrowestWithHitsEvery(apart) == 1);
    }
}

TEST_CASE("after the last of some fast hits, the flaps stay open for a third of a second and then shut as always")
{
    FlapsRig rig;
    rig.hit();
    rig.hear(0, 190);
    CHECK(rig.share() < 1); // Nobody knows yet that they are fast.
    rig.hit();
    rig.hear(0, 330);
    CHECK(rig.share() == 1);
    rig.hear(0, 100);
    CHECK(rig.share() == doctest::Approx(0.5).epsilon(0.1));
    rig.hear(0, 110);
    CHECK(rig.share() == 0);
}

TEST_CASE("a sound that goes on holds the flaps open, also when its loudness goes up and down fast")
{
    FlapsRig rig;
    rig.hear(0.3f, 3000);
    CHECK(rig.share() == 1);
    CHECK(rig.narrowest == 1);
    rig.hear(0, 100);
    CHECK(rig.share() == doctest::Approx(0.5));
    rig.hear(0, 100);
    CHECK(rig.share() == 0);

    CHECK(FlapsRig{}.narrowestWith(1, 100, 0.6f, 100) == 1);
    CHECK(FlapsRig{}.narrowestWith(1, 100, 0.4f, 100) == 1);
}

TEST_CASE("the hits of a quiet track open the flaps as far, a softer hit opens them less, and what is far softer does not")
{
    FlapsRig rig;
    rig.hit(0.02f);
    CHECK(rig.share() == 1);
    rig.hit(1);
    rig.hear(0, 990);
    rig.hit(0.25f); // 12 dB softer, a second later.
    CHECK(rig.share() == doctest::Approx(0.5).epsilon(0.05));
    rig.hit(1);
    rig.hear(0.2f, 1000); // 14 dB softer.
    CHECK(rig.share() == 0);
    rig.hear(0.2f, 2000); // After a while, that is how loud this track is.
    CHECK(rig.share() == 1);
    rig.hear(0.0005f, 20000); // Almost silence never is.
    CHECK(rig.share() == 0);
}

TEST_CASE("nothing of the song before is left after another one has come into view")
{
    FlapsRig rig;
    rig.hit(1);
    rig.flaps.forget();
    CHECK(rig.share() == 0);
    rig.hit(0.05f);
    CHECK(rig.share() == 1);
}
