// How the hits of a song look on a pedal, such as on the flaps of a tube drive, and that nothing flashes.

#include "mixer/HitsForTheEye.h"
#include "mixer/pedals/SwingForTheEye.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>

using namespace iconsequence;
using mixer::HitsForTheEye;
using mixer::swingFor;

namespace {
constexpr int milliseconds = 10; // Between two pictures.

struct FlapsRig {
    // For so long, a sound of this loudness goes into the first place.
    void hear(float loudness, int forMilliseconds = milliseconds)
    {
        for (int time = 0; time < forMilliseconds; time += milliseconds) {
            now += std::chrono::milliseconds{milliseconds};
            flaps.follow({loudness}, now);
            widest = std::max(widest, share());
            narrowest = std::min(narrowest, share());
        }
    }
    void hit(float loudness = 0.5f) { hear(loudness); }
    float share() const { return flaps.shares()[0]; }

    // How far the flaps shut between hits that come this many milliseconds after each other.
    float narrowestWithHitsEvery(int apart)
    {
        for (int hits = 0; hits < 12; ++hits) {
            hit();
            CHECK(share() == 1);
            if (hits == 6)
                narrowest = 1;
            hear(0, apart - milliseconds);
        }
        return narrowest;
    }

    HitsForTheEye flaps;
    HitsForTheEye::Clock::time_point now{};
    float widest = 0, narrowest = 1;
};
} // namespace

TEST_CASE("what goes up and down more than 3 times a second does so less and less, and from 6 times on it stays")
{
    CHECK(swingFor(0) == 1);
    CHECK(swingFor(3) == 1);
    CHECK(swingFor(4.5) == doctest::Approx(0.5));
    CHECK(swingFor(6) == 0);
    CHECK(swingFor(30) == 0);
}

TEST_CASE("the flaps fly open with a hit, stay for a moment, and are shut a third of a second later")
{
    FlapsRig rig;
    rig.hear(0, 500);
    CHECK(rig.share() == 0);
    rig.hit();
    CHECK(rig.share() == 1);
    rig.hear(0, 160);
    CHECK(rig.share() == 1);
    rig.hear(0, 80);
    CHECK(rig.share() > 0.2f);
    CHECK(rig.share() < 0.6f);
    rig.hear(0, 100);
    CHECK(rig.share() == 0);
}

TEST_CASE("the flaps shut between slow hits, less between faster ones, and stay open when 6 or more come in a second")
{
    CHECK(FlapsRig{}.narrowestWithHitsEvery(1000) == 0);
    CHECK(FlapsRig{}.narrowestWithHitsEvery(340) == 0);
    const auto withFour = FlapsRig{}.narrowestWithHitsEvery(250);
    CHECK(withFour > 0.3f);
    CHECK(withFour < 0.45f);
    CHECK(FlapsRig{}.narrowestWithHitsEvery(160) == 1);
    CHECK(FlapsRig{}.narrowestWithHitsEvery(50) == 1);
}

TEST_CASE("a sound that goes on holds the flaps open, and its end lets them go")
{
    FlapsRig rig;
    rig.hear(0.3f);
    rig.narrowest = 1;
    rig.hear(0.3f, 3000);
    CHECK(rig.narrowest == 1);
    rig.hear(0, 340);
    CHECK(rig.share() == 0);
}

TEST_CASE("the hits of a quiet track open the flaps as far, and what is only left of a hit does not")
{
    FlapsRig rig;
    rig.hit(0.02f);
    CHECK(rig.share() == 1);
    rig.hit(1);
    rig.widest = 0;
    rig.hear(0.2f, 1000); // 14 dB softer.
    CHECK(rig.share() < 0.4f);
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
