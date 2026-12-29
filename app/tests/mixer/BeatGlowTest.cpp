// How strongly the rings of the pumper's pedal shine while a song plays.

#include "app.h"
#include "mixer/pedals/BeatGlow.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {
double secondsOfStepAt(double beatsPerMinute)
{
    return 60 / beatsPerMinute / stepsPerBeat;
}
float glowAt(int step, double over, const mixer::NeonLight::Way& way = {}, double beatsPerMinute = 60)
{
    const auto seconds = secondsOfStepAt(beatsPerMinute);
    return mixer::glowOfBeat({.number = step, .over = over, .seconds = seconds}, way, seconds);
}
constexpr float halfway = 0.7f;
} // namespace

TEST_CASE("the rings have all their light on each beat, and lose more than half of it until the next")
{
    for (const int beat : {0, 4, 28}) {
        CAPTURE(beat);
        CHECK(glowAt(beat, 0) == 1);
        CHECK(glowAt(beat + 2, 0) == doctest::Approx(halfway));
        CHECK(glowAt(beat + 3, 0.999) == doctest::Approx(mixer::glowBetweenBeats).epsilon(0.001));
    }
    float before = 1.05f;
    for (int step = 0; step < 4; ++step)
        for (const double over : {0.0, 0.25, 0.5, 0.75}) {
            const float now = glowAt(step, over);
            CHECK(now < before);
            CHECK(now > before - 0.1f); // Softly.
            before = now;
        }
}

TEST_CASE("a step that comes late by the shuffle has less light")
{
    const mixer::NeonLight::Way way{.shuffle = Shuffle{100}};
    CHECK(glowAt(1, 0) > glowAt(1, 0, way));
    CHECK(glowAt(1, 0, way) == doctest::Approx(glowAt(1, 0.5)));
    CHECK(glowAt(4, 0, way) == 1);
}

TEST_CASE("backwards, the light comes where the beat is heard then, at the right edge of its step")
{
    const mixer::NeonLight::Way way{.direction = PlayDirection::backwards};
    for (const int beat : {28, 4, 0}) {
        CAPTURE(beat);
        CHECK(glowAt(beat, 1, way) == 1);
        CHECK(glowAt(beat + 1, 0.001, way) == doctest::Approx(mixer::glowBetweenBeats).epsilon(0.001));
    }
    CHECK(glowAt(3, 0, way) == doctest::Approx(halfway));
    CHECK(glowAt(0, 0, way) == doctest::Approx(glowAt(31, 1, way))); // From the start of the pattern to its end.
}

TEST_CASE("with more than three beats in a second, the rings keep all their light")
{
    CHECK(glowAt(2, 0, {}, 180) == doctest::Approx(halfway));
    CHECK(glowAt(2, 0, {}, 181) == 1);
    // The start of a short pattern is a beat, too.
    CHECK(glowAt(2, 0, {.patternSteps = 6}, 120) == doctest::Approx(halfway));
    CHECK(glowAt(2, 0, {.patternSteps = 5}, 120) == 1);
    CHECK(glowAt(1, 0, {.patternSteps = 2}, 120) == 1);
}
