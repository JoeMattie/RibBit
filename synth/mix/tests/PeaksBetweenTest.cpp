#include "synth/mix/PeaksBetween.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

/// What comes with each sample, in blocks of this size.
std::vector<float> peaksOf(const std::vector<float>& sound, std::size_t block = PeaksBetween::mostAtOnce)
{
    PeaksBetween between;
    std::vector<float> peaks(sound.size());
    for (std::size_t done = 0; done < sound.size(); done += block) {
        const std::size_t frames = std::min(block, sound.size() - done);
        between.raise(std::span(peaks).subspan(done, frames), std::span(sound).subspan(done, frames));
    }
    return peaks;
}

/// A tone at 0 dB. `turnsInFrame` is its share of the sample rate, and it starts `turns` into its first swing.
std::vector<float> tone(double turnsInFrame, double turns)
{
    std::vector<float> sound(2000);
    for (std::size_t frame = 0; frame < sound.size(); ++frame)
        sound[frame] =
            static_cast<float>(std::sin(2 * std::numbers::pi * (turns + turnsInFrame * static_cast<double>(frame))));
    return sound;
}

float highest(const std::vector<float>& values)
{
    return std::ranges::max(std::span(values).subspan(100));
}

} // namespace

TEST_CASE("a peak between two samples is found where no sample gets there")
{
    // A quarter of the rate, so that each sample stands at 0.71, up or down.
    const std::vector<float> sound = tone(0.25, 0.125);
    CHECK(highest(sound) < 0.708f);
    CHECK(highest(peaksOf(sound)) == doctest::Approx(1).epsilon(0.01));
}

TEST_CASE("tones up to 18 kHz at 44.1 kHz are found to within 0.3 dB")
{
    for (const double hertz : {50.0, 1000.0, 5000.0, 9000.0, 13001.0, 16001.0, 18001.0}) {
        CAPTURE(hertz);
        const float found = highest(peaksOf(tone(hertz / 44100, 0.1)));
        CHECK(20 * std::log10(found) > -0.3f);
        CHECK(20 * std::log10(found) < 0.1f);
    }
}

TEST_CASE("a peak comes lateBy frames after the sample before it")
{
    std::vector<float> sound(100);
    sound[40] = sound[41] = 1;
    const std::vector<float> peaks = peaksOf(sound);
    const auto loudest = static_cast<int>(std::ranges::max_element(peaks) - peaks.begin());
    CHECK(loudest == 40 + PeaksBetween::lateBy);
    CHECK(peaks[static_cast<std::size_t>(loudest)] > 1.1f);
}

TEST_CASE("a level that is higher already stays, and blocks of any size give the same")
{
    const std::vector<float> sound = tone(0.31, 0);
    CHECK(peaksOf(sound, 1) == peaksOf(sound));
    CHECK(peaksOf(sound, 7) == peaksOf(sound));

    PeaksBetween between;
    std::vector<float> levels(PeaksBetween::mostAtOnce, 5.0f);
    between.raise(levels, std::span(sound).first(levels.size()));
    CHECK(std::ranges::all_of(levels, [](float level) { return level == 5.0f; }));
}
