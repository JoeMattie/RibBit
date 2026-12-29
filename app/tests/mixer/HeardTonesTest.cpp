#include "../controls/Rig.h"
#include "mixer/HeardTones.h"

#include <cmath>
#include <numbers>

using namespace iconsequence;
using namespace std::chrono_literals;
using mixer::HeardTones;

namespace {
// The tones of an EQ that has just been opened.
struct Watching {
    explicit Watching(double rate = 48000) : sampleRate(rate) { tones.update(sound, sampleRate, now, 0); }

    // The same on both sides.
    void hear(double hertz, double loudness, double seconds = 0.1)
    {
        std::vector<float> samples(static_cast<size_t>(seconds * sampleRate));
        for (size_t frame = 0; frame < samples.size(); ++frame)
            samples[frame] = static_cast<float>(
                loudness * std::sin(2 * std::numbers::pi * hertz * static_cast<double>(frame) / sampleRate));
        sound.add(samples, samples);
    }

    void look(std::chrono::milliseconds later, double delay = 0)
    {
        now += later;
        hasMoved = tones.update(sound, sampleRate, now, delay);
    }

    float levelOf(double hertz) const { return tones.levels()[static_cast<size_t>(columnOf(hertz))]; }
    static int columnOf(double hertz) { return static_cast<int>(HeardTones::columnCount * std::log10(hertz / 20) / 3); }
    int loudestColumn() const
    {
        const auto& levels = tones.levels();
        return static_cast<int>(std::max_element(levels.begin(), levels.end()) - levels.begin());
    }

    const double sampleRate;
    WatchedSound sound;
    HeardTones tones;
    HeardTones::Clock::time_point now{};
    bool hasMoved = false;
};
} // namespace

TEST_CASE("a tone stands where it lies on the curve, and as high as it is loud")
{
    for (const double rate : {44100.0, 48000.0, 96000.0})
        for (const double hertz : {60.0, 1000.0, 15000.0}) {
            CAPTURE(rate);
            CAPTURE(hertz);
            Watching eq{rate};
            eq.hear(hertz, 0.5);
            eq.look(33ms);
            CHECK(eq.hasMoved);
            CHECK(eq.levelOf(hertz) == doctest::Approx(-6).epsilon(0.35)); // A tone between two lines loses 1.4 dB.
            const auto place = Watching::columnOf(hertz);
            CHECK(std::abs(eq.loudestColumn() - place) <= (hertz < 100 ? 25 : 2)); // The lines lie 12 to 23 Hz apart.
            CHECK(eq.levelOf(hertz < 5000 ? 10 * hertz : hertz / 10) == HeardTones::bottom);
        }
}

TEST_CASE("the bass is not coarse at a low sample rate, as of a headset with a microphone")
{
    for (const double rate : {8000.0, 16000.0, 32000.0}) {
        CAPTURE(rate);
        Watching eq{rate};
        eq.hear(60, 0.5, 0.6);
        eq.look(50ms);
        CHECK(eq.levelOf(60) == doctest::Approx(-6).epsilon(0.35));
        CHECK(eq.levelOf(80) < eq.levelOf(60) - 25);
    }
}

TEST_CASE("a short drum is in the picture whenever it came since the last one, at every sample rate")
{
    for (const double rate : {44100.0, 48000.0, 96000.0, 192000.0})
        for (const double secondsBefore : {0.01, 0.025, 0.045}) {
            CAPTURE(rate);
            CAPTURE(secondsBefore);
            Watching eq{rate};
            eq.hear(1000, 0.5, 0.005);
            eq.hear(1000, 0, secondsBefore);
            eq.look(50ms);
            CHECK(eq.levelOf(1000) > -50);
        }
}

TEST_CASE("a tone falls smoothly when nothing comes any more, and then nothing is drawn")
{
    Watching eq;
    eq.hear(1000, 0.5);
    eq.look(33ms);
    float before = eq.levelOf(1000);
    auto time = 0ms;
    for (; before > HeardTones::bottom; time += 33ms) {
        REQUIRE(time < 3s);
        eq.look(33ms);
        CHECK(eq.hasMoved);
        CHECK(eq.levelOf(1000) < before);
        CHECK(eq.levelOf(1000) > before - 2);
        before = eq.levelOf(1000);
    }
    CHECK(time > 1s);
    eq.look(100ms); // For the tones beside it.
    eq.look(33ms);
    CHECK_FALSE(eq.hasMoved);
}

TEST_CASE("a tone waits until it is heard")
{
    Watching eq;
    eq.hear(1000, 0.5);
    eq.look(33ms, 0.2);
    CHECK_FALSE(eq.hasMoved);
    eq.look(150ms, 0.2);
    CHECK_FALSE(eq.hasMoved);
    eq.look(51ms, 0.2);
    CHECK(eq.hasMoved);
    CHECK(eq.levelOf(1000) > -10);
}

TEST_CASE("what has just come to the ears does not fall, and goes down to much softer tones")
{
    Watching pumper;
    pumper.hear(1000, 0.5);
    pumper.look(50ms);
    const auto place = static_cast<size_t>(Watching::columnOf(1000));
    CHECK(pumper.tones.justHeard()[place] == pumper.tones.levels()[place]);
    pumper.look(50ms); // Nothing new.
    CHECK(pumper.tones.justHeard()[place] == HeardTones::silence);
    CHECK(pumper.tones.levels()[place] > -10);

    pumper.hear(1000, 0.00003);
    pumper.look(50ms);
    CHECK(pumper.tones.justHeard()[place] == doctest::Approx(-90).epsilon(0.03));
}
