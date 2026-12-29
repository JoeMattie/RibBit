// When the echoes of a delay light up on its pedal.

#include "mixer/EchoesForTheEye.h"

#include <doctest/doctest.h>

#include <chrono>

using namespace iconsequence;
using mixer::EchoesForTheEye;
using mixer::swingFor;

namespace {
constexpr int milliseconds = 10; // Between two pictures.
constexpr double secondsOfStep = 0.1;
constexpr LoudnessOfSides onBothSides{0.5f, 0.5f}, onTheLeft{0.5f, 0};

struct TubeRig {
    // For so long, this goes into the first place.
    void hear(LoudnessOfSides loudness, int forMilliseconds = milliseconds)
    {
        LoudnessIntoDelays sound;
        sound.left[0] = loudness.left;
        sound.right[0] = loudness.right;
        sound.heldBack[0] = heldBack;
        for (int time = 0; time < forMilliseconds; time += milliseconds) {
            now += std::chrono::milliseconds{milliseconds};
            echoes.follow(sound, now, delayOfDevice);
        }
    }
    float light(bool isLeft, size_t echo) const
    {
        const auto lights = echoes.lightsOf(0, delay, secondsOfStep);
        return (isLeft ? lights.left : lights.right).at(echo);
    }
    // How many milliseconds after the sound, or -1 for never. It is a new one for each.
    int shinesAfter(bool isLeft, size_t echo, LoudnessOfSides sound = onBothSides)
    {
        echoes.forget();
        hear({}, 100);
        hear(sound);
        for (int time = 0; time < 3000; time += milliseconds) {
            if (light(isLeft, echo) > 0.9f)
                return time;
            hear({});
        }
        return -1;
    }

    Delay delay{.left = EchoSteps{4}, .right = EchoSteps{6}, .repeats = Repeats{90}};
    double delayOfDevice = 0;
    float heldBack = 0; // By Duck.
    EchoesForTheEye echoes;
    EchoesForTheEye::Clock::time_point now{std::chrono::seconds{1000}};
};
} // namespace

TEST_CASE("each echo in the tube lights up when one hears it")
{
    TubeRig rig;
    for (const double late : {0.0, 0.2}) { // As with wireless headphones, where everything is heard later.
        CAPTURE(late);
        rig.delayOfDevice = late;
        const auto isAt = [&](int found, int expected) {
            CAPTURE(found);
            CHECK(std::abs(found - expected - juce::roundToInt(1000 * late)) <= milliseconds);
        };
        isAt(rig.shinesAfter(true, 0), 400);
        isAt(rig.shinesAfter(true, 2), 1200);
        isAt(rig.shinesAfter(false, 0), 600);
        isAt(rig.shinesAfter(false, 1), 1200);
    }
}

TEST_CASE("what goes up and down more than twice a second does so less and less, and from 3 times on it stays")
{
    CHECK(swingFor(0) == 1);
    CHECK(swingFor(2) == 1);
    CHECK(swingFor(2.5) == doctest::Approx(0.5));
    CHECK(swingFor(3) == 0);
    CHECK(swingFor(30) == 0);
}

TEST_CASE("an echo shines for a moment, and is dark half a second later")
{
    TubeRig rig;
    REQUIRE(rig.shinesAfter(true, 0) > 0);
    rig.hear({}, 310);
    CHECK(rig.light(true, 0) == 1);
    rig.hear({}, 90);
    CHECK(rig.light(true, 0) > 0.3f);
    CHECK(rig.light(true, 0) < 0.7f);
    rig.hear({}, 120);
    CHECK(rig.light(true, 0) == 0);
}

TEST_CASE("only the echoes of the side light up that a sound is on")
{
    TubeRig rig;
    CHECK(rig.shinesAfter(true, 0, onTheLeft) > 0);
    CHECK(rig.shinesAfter(false, 0, onTheLeft) == -1);
}

TEST_CASE("echoes that come too fast for the eye shine on")
{
    TubeRig rig;
    for (int hit = 0; hit < 20; ++hit) {
        rig.hear(onBothSides);
        rig.hear({}, 90);
        if (hit > 5)
            CHECK(rig.light(true, 0) == 1);
    }
}

TEST_CASE("there is a light for each echo that the tube shows, and none is left of a song before")
{
    TubeRig rig;
    rig.hear(onBothSides, 3000);
    const auto lights = rig.echoes.lightsOf(0, rig.delay, secondsOfStep);
    CHECK(lights.left == std::vector<float>(5, 1.0f)); // After 4, 8, 12, 16 and 20 steps.
    CHECK(lights.right == std::vector<float>(3, 1.0f));
    CHECK(rig.echoes.lightsOf(1, rig.delay, secondsOfStep).left == std::vector<float>(5, 0.0f));

    rig.echoes.forget();
    rig.hear({}, 500);
    CHECK(rig.echoes.lightsOf(0, rig.delay, secondsOfStep).left == std::vector<float>(5, 0.0f));
}

TEST_CASE("with Ping-pong, the lights jump from side to side, also for a sound that is only on one side")
{
    TubeRig rig;
    rig.delay.pingPong = true;
    for (const auto& sound : {onBothSides, onTheLeft, LoudnessOfSides{0, 0.5f}}) {
        const auto isAt = [&](int found, int expected) {
            CAPTURE(found);
            CHECK(std::abs(found - expected) <= milliseconds);
        };
        isAt(rig.shinesAfter(true, 0, sound), 400);
        isAt(rig.shinesAfter(false, 0, sound), 1000);
        isAt(rig.shinesAfter(true, 1, sound), 1400);
        isAt(rig.shinesAfter(false, 1, sound), 2000);
    }
}

TEST_CASE("an echo that Duck holds back stays dark, and the next one in the gap shines")
{
    TubeRig rig;
    rig.hear({}, 100);
    rig.hear(onBothSides);
    rig.heldBack = 1;
    rig.hear({}, 450);
    CHECK(rig.light(true, 0) == 0); // It came 400 ms after the sound.
    rig.heldBack = 0;
    rig.hear({}, 100);
    CHECK(rig.light(true, 0) == 0); // It does not come up later.
    rig.hear({}, 270);
    CHECK(rig.light(true, 1) == 1);
}
