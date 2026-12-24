#include "synth/voices/Oscillator.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 44100;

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
    oscillator.start(&table, 1, from, 0);
    double loudest = 0;
    const auto pitchAt = [&](int frame) { return std::lerp(from, to, static_cast<double>(frame) / frames); };
    for (int frame = 0; frame < frames; ++frame) {
        if (frame % longestTick == 0)
            oscillator.beginTick(pitchAt(frame), pitchAt(frame + longestTick), longestTick);
        const double sample = std::abs(static_cast<double>(oscillator.next()));
        if (pitchAt(frame + 1) * static_cast<double>(harmonic) > WaveTable::highestPitch)
            loudest = std::max(loudest, sample);
    }
    return loudest;
}

} // namespace

TEST_CASE("no harmonic goes too high, however fast the pitch moves")
{
    const double lowest = 65.4 / sampleRate;
    const double highest = 8372.0 / sampleRate;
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
    double pitch = 0.0025;
    oscillator.start(&table, 1, pitch, 0);
    double before = 0;
    double steepest = 0;
    for (int frame = 0; frame < 100000; ++frame) {
        if (frame % longestTick == 0) {
            oscillator.beginTick(pitch, pitch * 1.0001, longestTick);
            pitch *= 1.0001;
        }
        const double sample = static_cast<double>(oscillator.next());
        // The tone itself moves this fast at most.
        steepest = std::max(steepest, std::abs(sample - before) - 2 * 0.7072 * std::sin(3.1416 * 161 * pitch));
        before = sample;
    }
    CHECK(before == 0);
    CHECK(steepest < 1e-3);
}

TEST_CASE("a tone that jumps too high fades out at its last pitch, and comes back at the new one")
{
    const WaveTable table = onlyHarmonic(1);
    const double low = 4186 / sampleRate;
    const double tooHigh = 33488 / sampleRate;
    Oscillator oscillator;
    oscillator.start(&table, 1, low, 0);
    double cycle = 0;
    double loudness = 1;
    const auto check = [&](double pitch, double heardPitch, double loudnessAfter, int ticks) {
        double worst = 0;
        const double step = (loudnessAfter > loudness ? 1 : -1) / (0.005 * sampleRate);
        for (int tick = 0; tick < ticks; ++tick) {
            oscillator.beginTick(pitch, pitch, longestTick);
            const double start = loudness;
            const double end = start == loudnessAfter ? start : std::clamp(start + step * longestTick, 0.0, 1.0);
            for (int frame = 1; frame <= longestTick; ++frame) {
                cycle += start == 0 && end == 0 ? pitch : heardPitch;
                loudness = std::lerp(start, end, static_cast<double>(frame) / longestTick);
                const double wanted = std::sqrt(0.5) * loudness * std::sin(2 * std::numbers::pi * cycle);
                worst = std::max(worst, std::abs(static_cast<double>(oscillator.next()) - wanted));
            }
        }
        return worst;
    };
    CHECK(check(low, low, 1, 20) < 1e-5);
    CHECK(check(tooHigh, low, 0, 30) < 1e-5);
    CHECK(loudness == 0);
    CHECK(check(low, low, 1, 5) < 1e-5);
    CHECK(loudness < 1);
    CHECK(check(tooHigh, low, 0, 2) < 1e-5); // It turns round halfway.
}
