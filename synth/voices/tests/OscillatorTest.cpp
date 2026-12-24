#include "synth/voices/Oscillator.h"

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

using namespace iconsequence;

namespace {

/// A wave with a single harmonic, so that anything heard is known to come from it.
WaveTable onlyHarmonic(std::size_t number)
{
    std::vector<Harmonic> harmonics(number);
    harmonics.back().sine = 1;
    return WaveTable(harmonics);
}

/// The loudest that the only harmonic in the table gets while it is too high for the sample rate, as the
/// pitch moves in a straight line.
double loudestWhenTooHigh(const WaveTable& table, std::size_t harmonic, double from, double to, int frames)
{
    Oscillator oscillator;
    oscillator.start(table, from);
    double loudest = 0;
    for (int frame = 0; frame < frames; ++frame) {
        if (frame % longestTick == 0)
            oscillator.beginTick(table, std::lerp(from, to, static_cast<double>(frame + longestTick) / frames), longestTick);
        const double sample = std::abs(static_cast<double>(oscillator.next()));
        const double speed = std::lerp(from, to, static_cast<double>(frame + 1) / frames);
        if (speed * static_cast<double>(harmonic) > 0.45)
            loudest = std::max(loudest, sample);
    }
    return loudest;
}

} // namespace

TEST_CASE("no harmonic goes too high, however fast the pitch moves")
{
    const double lowest = 65.4 / 44100;
    const double highest = 8372.0 / 44100;
    for (const std::size_t harmonic : {2, 5, 40, 161, 256}) {
        const WaveTable table = onlyHarmonic(harmonic);
        for (const int frames : {16, 592, 4096}) { // 592 samples are a quarter step at 280 beats a minute.
            CAPTURE(harmonic);
            CAPTURE(frames);
            CHECK(loudestWhenTooHigh(table, harmonic, lowest, highest, frames) == 0);
            CHECK(loudestWhenTooHigh(table, harmonic, highest, lowest, frames) == 0);
        }
    }
}

TEST_CASE("a harmonic that becomes too high fades out when the pitch rises slowly")
{
    const WaveTable table = onlyHarmonic(161);
    Oscillator oscillator;
    double speed = 0.0025;
    oscillator.start(table, speed);
    double before = 0;
    double steepest = 0;
    for (int frame = 0; frame < 100000; ++frame) {
        if (frame % longestTick == 0)
            oscillator.beginTick(table, speed *= 1.0001, longestTick);
        const double sample = static_cast<double>(oscillator.next());
        // The tone itself moves this fast at most.
        steepest = std::max(steepest, std::abs(sample - before) - 2 * 0.7072 * std::sin(3.1416 * 161 * speed));
        before = sample;
    }
    CHECK(before == 0);
    CHECK(steepest < 1e-3);
}
