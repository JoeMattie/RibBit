#include "synth/instruments/Presets.h"
#include "synth/voices/tests/Measure.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <numeric>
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

} // namespace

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
