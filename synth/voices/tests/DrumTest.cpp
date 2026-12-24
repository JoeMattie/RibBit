#include "synth/instruments/Presets.h"
#include "synth/voices/tests/Measure.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <span>
#include <string_view>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

Settings settingsOf(std::string_view preset)
{
    const auto found = std::ranges::find(builtInPresets(), preset, [](const Preset& each) { return each.sound.name; });
    REQUIRE(found != builtInPresets().end());
    Settings settings;
    for (const auto& [id, value] : found->sound.controls)
        settings[id].value = value;
    return settings;
}

/// The power of one hit from moment to moment, averaged over all steps, because each has its own noise.
std::vector<double> averageHit(std::string_view preset)
{
    std::vector<double> power(static_cast<std::size_t>(framesIn(0.125)));
    for (int step = 0; step < stepCount; ++step) {
        Recorder recorder({settingsOf(preset)});
        recorder.start(Note{}, step);
        recorder.record(static_cast<int>(power.size()));
        for (std::size_t frame = 0; frame < power.size(); ++frame)
            power[frame] += std::pow(static_cast<double>(recorder.left[frame]), 2) / stepCount;
    }
    return power;
}

double averageBetween(const std::vector<double>& power, double fromSeconds, double toSeconds)
{
    const auto first = power.begin() + framesIn(fromSeconds);
    const auto last = power.begin() + framesIn(toSeconds);
    return std::accumulate(first, last, 0.0) / static_cast<double>(last - first);
}

/// The frames where the wave goes through zero.
std::vector<int> crossingsOf(std::span<const float> sound)
{
    std::vector<int> crossings;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        if ((sound[frame - 1] < 0) != (sound[frame] < 0))
            crossings.push_back(static_cast<int>(frame));
    return crossings;
}

} // namespace

TEST_CASE("every drum ends by itself, also when the key stays down")
{
    int drums = 0;
    for (const Preset& preset : builtInPresets()) {
        if (!preset.sound.isDrum)
            continue;
        CAPTURE(preset.sound.name);
        ++drums;
        Recorder recorder({settingsOf(preset.sound.name)});
        recorder.start(Note{});
        recorder.recordSeconds(5);
        CHECK(recorder.isSilent());
        CHECK(peakOf(recorder.sound(0, 0.1)) > 0.05);
        CHECK(peakOf(recorder.sound(4.9)) == 0);
    }
    CHECK(drums == 5);
}

TEST_CASE("the kick starts high and falls below 60 Hz within 30 ms")
{
    Recorder recorder({settingsOf("Kick")});
    recorder.start(Note{});
    recorder.recordSeconds(0.25);
    const std::vector<int> crossings = crossingsOf(recorder.left);
    REQUIRE(crossings.size() > 5);
    const auto framesOfHalfWave = [](double hertz) { return sampleRate / hertz / 2; };
    CHECK(crossings.front() < framesOfHalfWave(150));
    for (std::size_t index = 1; index < crossings.size(); ++index)
        if (crossings[index - 1] >= framesIn(0.03))
            CHECK(crossings[index] - crossings[index - 1] > framesOfHalfWave(60));
}

TEST_CASE("the clap is about as loud as the snare")
{
    const double clap = averageBetween(averageHit("Clap"), 0, 0.125);
    const double snare = averageBetween(averageHit("Snare"), 0, 0.125);
    CHECK(std::abs(decibels(std::sqrt(clap / snare))) < 2);
}

TEST_CASE("the clap starts with several quick bursts")
{
    const std::vector<double> clap = averageHit("Clap");
    for (int burst = 1; burst <= 3; ++burst) {
        CAPTURE(burst);
        const double start = burst * 0.011;
        CHECK(averageBetween(clap, start, start + 0.002) > 1.5 * averageBetween(clap, start - 0.002, start));
    }
}
