// The measuring tools, tried on sounds that are worked out here and have a known answer.

#include "tests/sound/Measuring.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numbers>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 44100;

std::vector<float> sineWave(double hertz, double level, int frames)
{
    std::vector<float> wave;
    for (int frame = 0; frame < frames; ++frame)
        wave.push_back(static_cast<float>(level * std::sin(2 * std::numbers::pi * hertz * frame / sampleRate)));
    return wave;
}

double loudestAbove8kHz(const std::vector<float>& sound, double rate)
{
    double loudest = 0;
    for (const double sample : above8kHz(sound, rate))
        loudest = std::max(loudest, std::abs(sample));
    return loudest;
}

} // namespace

TEST_CASE("the tools measure pitch and level right")
{
    for (const double hertz : {65.4, 440.0, 4186.0, 8372.0}) {
        CAPTURE(hertz);
        const std::vector<float> wave = sineWave(hertz, 0.25, 22050);
        CHECK(std::abs(centsBetween(hertzIn(wave, sampleRate), hertz)) < 0.01);
        CHECK(cyclesBetween(wave, 5000, 15000) == doctest::Approx(hertz * 10000 / sampleRate).epsilon(1e-4));
        CHECK(rmsOf(wave) == doctest::Approx(0.25 / std::numbers::sqrt2).epsilon(0.005));
        CHECK(envelopeOf(wave, hertz, sampleRate)[10000] == doctest::Approx(0.25).epsilon(0.001));
    }
}

TEST_CASE("the tools find a stray tone, and nothing in a clean one")
{
    std::vector<float> wave = sineWave(1000, 0.25, 32768);
    CHECK(strayTones(wave, 1000, sampleRate) < -90);
    const std::vector<float> stray = sineWave(1777, 0.00025, 32768); // 60 dB down
    std::ranges::transform(wave, stray, wave.begin(), std::plus{});
    CHECK(strayTones(wave, 1000, sampleRate) == doctest::Approx(-60).epsilon(0.03));
}

TEST_CASE("the filter for clicks keeps what is above 8 kHz and nothing far below it")
{
    // Twice through a Butterworth filter leaves half of a tone at the edge.
    const auto keptOf = [](double hertz) {
        const std::vector<double> rest = above8kHz(sineWave(hertz, 1, 8820), sampleRate);
        double sum = 0;
        for (std::size_t frame = 2000; frame < 6000; ++frame)
            sum += rest[frame] * rest[frame];
        return std::sqrt(2 * sum / 4000);
    };
    CHECK(keptOf(8000) == doctest::Approx(0.5).epsilon(0.01));
    CHECK(keptOf(16000) > 0.99);
    CHECK(keptOf(4000) < 0.0001);
}

TEST_CASE("a sine wave that is cut at its peak clicks as loud as the spec says")
{
    // C-2 at 48,000 samples per second, with its peak at -15 dBFS.
    constexpr double rate = 48000;
    std::vector<float> wave = sineWave(261.6256 * sampleRate / rate, 0.177828, 24000);
    const auto peak = std::max_element(wave.begin() + 12000, wave.begin() + 12000 + 184);
    std::fill(peak + 1, wave.end(), 0.0f);
    CHECK(std::abs(decibels(loudestAbove8kHz(wave, rate)) + 24.5) < 0.5);
}

TEST_CASE("the tool for gaps between tones hears a tone in the gap and none beside it")
{
    const auto levelIn = [](double hertz) {
        return levelsNear(sineWave(hertz, 0.25, 8820), 7325, 350, sampleRate)[4410];
    };
    CHECK(levelIn(7325) == doctest::Approx(0.25).epsilon(0.001));
    CHECK(levelIn(7200) == doctest::Approx(0.25).epsilon(0.001));
    CHECK(decibels(levelIn(8372)) < -80); // C-7
    CHECK(decibels(levelIn(6279)) < -80); // The nearest tone of a sub two octaves below it.
}
