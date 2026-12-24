#include "synth/instruments/Presets.h"
#include "synth/voices/tests/Measure.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <span>
#include <string>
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

constexpr std::array rates{44100.0, 48000.0};

/// The power of one hit from moment to moment, averaged over all steps, because each has its own noise.
class AverageHit {
public:
    AverageHit(std::string_view preset, double rateToUse)
        : rate(rateToUse), power(static_cast<std::size_t>(framesIn(seconds, rateToUse)))
    {
        for (int step = 0; step < stepCount; ++step) {
            Recorder recorder({settingsOf(preset)}, rate);
            recorder.start(Note{}, step);
            recorder.record(static_cast<int>(power.size()));
            for (std::size_t frame = 0; frame < power.size(); ++frame)
                power[frame] += std::pow(static_cast<double>(recorder.left[frame]), 2) / stepCount;
        }
    }

    double between(double fromSeconds, double toSeconds) const
    {
        const auto first = power.begin() + framesIn(fromSeconds, rate);
        const auto last = power.begin() + framesIn(toSeconds, rate);
        return std::accumulate(first, last, 0.0) / static_cast<double>(last - first);
    }

    static constexpr double seconds = 0.125;

private:
    double rate;
    std::vector<double> power;
};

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

TEST_CASE("five presets are marked as drums")
{
    std::vector<std::string> drums;
    for (const Preset& preset : builtInPresets())
        if (preset.sound.isDrum)
            drums.push_back(preset.sound.name);
    CHECK(drums == std::vector<std::string>{"Kick", "Snare", "Hat", "Clap", "Cymbal"});
}

TEST_CASE("every drum ends by itself, also when the key stays down")
{
    for (const Preset& preset : builtInPresets())
        for (const double rate : rates) {
            if (!preset.sound.isDrum)
                continue;
            CAPTURE(preset.sound.name);
            CAPTURE(rate);
            Recorder recorder({settingsOf(preset.sound.name)}, rate);
            recorder.start(Note{});
            recorder.recordSeconds(5);
            CHECK(recorder.isSilent());
            CHECK(peakOf(recorder.sound(0, 0.1)) > 0.05);
            CHECK(peakOf(recorder.sound(4.9)) == 0);
        }
}

TEST_CASE("a sound that dies away by itself does so in the same way after a short note")
{
    int sounds = 0;
    for (const Preset& preset : builtInPresets()) {
        const Settings settings = settingsOf(preset.sound.name);
        const auto sustain = settings.find("sustain");
        if (preset.sound.name == "Cymbal" || sustain == settings.end() || sustain->second.value != ControlValue{0.0})
            continue; // The Cymbal ends sooner on purpose, so that quick hits do not run together.
        CAPTURE(preset.sound.name);
        ++sounds;
        Recorder shortNote({settings});
        Recorder longNote({settings});
        for (Recorder* recorder : {&shortNote, &longNote}) {
            recorder->start(Note{});
            recorder->recordSeconds(0.125);
        }
        shortNote.release();
        for (Recorder* recorder : {&shortNote, &longNote})
            recorder->recordSeconds(2);
        double farthest = 0;
        for (std::size_t frame = 0; frame < longNote.left.size(); ++frame)
            farthest = std::max(farthest, std::abs(static_cast<double>(shortNote.left[frame]) - longNote.left[frame]));
        CHECK(farthest < 0.0001);
    }
    CHECK(sounds == 7); // The other four drums, Pluck, Toy Bell and Laser.
}

TEST_CASE("the kick starts high and falls below 60 Hz within 30 ms")
{
    for (const double rate : rates) {
        CAPTURE(rate);
        Recorder recorder({settingsOf("Kick")}, rate);
        recorder.start(Note{});
        recorder.recordSeconds(0.25);
        const std::vector<int> crossings = crossingsOf(recorder.left);
        REQUIRE(!crossings.empty());
        const auto framesOfHalfWave = [rate](double hertz) { return rate / hertz / 2; };
        CHECK(crossings.front() < framesOfHalfWave(150));
        int halfWaves = 0;
        for (std::size_t index = 1; index < crossings.size(); ++index)
            if (crossings[index - 1] >= framesIn(0.03, rate)) {
                ++halfWaves;
                CHECK(crossings[index] - crossings[index - 1] > framesOfHalfWave(60));
            }
        CHECK(halfWaves > 10); // About 50 Hz for the rest of the quarter second.
    }
}

TEST_CASE("the clap is about as loud as the snare")
{
    for (const double rate : rates) {
        CAPTURE(rate);
        const double clap = AverageHit("Clap", rate).between(0, AverageHit::seconds);
        const double snare = AverageHit("Snare", rate).between(0, AverageHit::seconds);
        CHECK(std::abs(decibels(std::sqrt(clap / snare))) < 2);
    }
}

TEST_CASE("the clap starts with several quick bursts")
{
    for (const double rate : rates) {
        CAPTURE(rate);
        const AverageHit clap("Clap", rate);
        for (int burst = 1; burst <= 3; ++burst) {
            CAPTURE(burst);
            const double start = burst * 0.011;
            CHECK(clap.between(start, start + 0.002) > 1.5 * clap.between(start - 0.002, start));
        }
    }
}
