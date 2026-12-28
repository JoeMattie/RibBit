#include "synth/instruments/ControlTable.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <numeric>
#include <vector>

using namespace iconsequence;

namespace {

/// Without a jump, so that it has no overshoot, but not around zero.
const DrawnWave hills{"Hills", {5'000, 5'300, 5'200, 5'900, 5'100, 5'100, 4'800, 5'000}};

float at(const HeldSource& source, double phase)
{
    return source.source.table->layerFor(0).at(phase);
}

double heightAt(const DrawnWave& wave, double phase)
{
    const double place = phase * static_cast<double>(wave.points.size() - 1);
    const auto before = static_cast<std::size_t>(place);
    return std::lerp(wave.points.at(before), wave.points.at(before + 1), place - static_cast<double>(before));
}

OscillatorSound soundOf(const ControlValues& settings)
{
    return OscillatorSound(settings, Identity{});
}

ControlValues drawn(const DrawnWave& wave, double width = 50)
{
    return {{"waveform", "drawn"}, {"drawn_wave", wave}, {"width", width}};
}

} // namespace

TEST_CASE("a drawn wave has the form of its points, as wide as Width says and around zero")
{
    constexpr int places = 4'000;
    for (const double percent : {50.0, 20.0, 5.0}) {
        CAPTURE(percent);
        const HeldSource source = sourceOf(hills, percent);
        std::vector<double> wanted;
        for (int place = 0; place < places; ++place)
            wanted.push_back(heightAt(hills, bent(static_cast<double>(place) / places, percent / 100)));
        const double middle = std::accumulate(wanted.begin(), wanted.end(), 0.0) / places;
        const auto highest = static_cast<int>(std::ranges::max_element(wanted) - wanted.begin());
        const double gain = double{at(source, static_cast<double>(highest) / places)}
            / (wanted[static_cast<std::size_t>(highest)] - middle);
        double furthest = 0;
        for (int place = 0; place < places; ++place)
            furthest = std::max(furthest, std::abs(double{at(source, static_cast<double>(place) / places)}
                                                   - gain * (wanted[static_cast<std::size_t>(place)] - middle)));
        CHECK(furthest < 0.02);
    }
}

TEST_CASE("a drawn line from the bottom to the top is the wave Saw, however high it is and wherever it stands")
{
    for (const DrawnWave& wave : {DrawnWave{"", {-10'000, 10'000}}, DrawnWave{"", {0, 1}}, DrawnWave{"", {9'000, 9'500, 10'000}}})
        for (const double percent : {50.0, 20.0}) {
            const HeldSource saw = sourceOf(Waveform::saw, percent);
            const HeldSource line = sourceOf(wave, percent);
            const std::size_t fullest = saw.source.table->layerNumberFor(0);
            for (const std::size_t layer : {std::size_t{0}, fullest / 2, fullest})
                for (double phase = 0; phase < 1; phase += 0.0123)
                    CHECK(std::abs(line.source.table->layer(layer).at(phase)
                              - saw.source.table->layer(layer).at(phase)) < 1e-4f);
        }
}

TEST_CASE("a drawn wave that is flat is silent")
{
    for (const double percent : {50.0, 20.0})
        for (const int height : {0, 7'000}) {
            const HeldSource flat = sourceOf(DrawnWave{"Flat", std::vector<std::int16_t>(100, static_cast<std::int16_t>(height))}, percent);
            for (double phase = 0; phase < 1; phase += 0.0123)
                CHECK(at(flat, phase) == 0);
        }
}

TEST_CASE("a sound plays its own drawn wave, and the usual one without any")
{
    const DrawnWave other{"Hills", {0, 1, 2, 0}};
    CHECK(soundOf(drawn(hills)).source() == sourceOf(hills, 50).source);
    CHECK(soundOf(drawn(hills, 20)).source() == sourceOf(hills, 20).source);
    CHECK(soundOf(drawn(hills)) != soundOf(drawn(hills, 20)));
    CHECK(soundOf(drawn(hills)).source() != soundOf(drawn(other)).source());
    CHECK(soundOf(drawn(hills)).source() == soundOf(drawn({"Another name", hills.points})).source());

    ControlValues saw = drawn(hills);
    saw["waveform"] = "saw";
    CHECK(soundOf(saw).source() == sourceOf(Waveform::saw, 50).source);

    for (const ControlValues& settings : {ControlValues{{"waveform", "drawn"}}, drawn({"Empty", {}}), drawn({"One", {5}})}) {
        CHECK(soundOf(settings).choice<Waveform>(Control::waveform) == Waveform::pulse);
        CHECK(soundOf(settings).source() == pulseOf(50));
    }
}

TEST_CASE("another oscillator takes over a drawn wave, too, and nothing that this version does not know")
{
    ControlValues settings = drawn(hills, 20);
    settings["from_the_future"] = 3.0;
    CHECK(settingsOfOneOscillator(settings) == drawn(hills, 20));
}

TEST_CASE("somebody who draws for a long time leaves only a few tables behind")
{
    std::vector<std::weak_ptr<const WaveTable>> made;
    const HeldSource held = sourceOf(hills, 50);
    for (std::int16_t stroke = 0; stroke < 30; ++stroke)
        made.push_back(sourceOf(DrawnWave{"", {0, stroke, 100, 0}}, 50).table);
    sourceOf(Waveform::saw, 50); // Any request lets go of what is too much.
    CHECK(std::ranges::count_if(made, [](const auto& table) { return !table.expired(); })
        <= static_cast<std::ptrdiff_t>(unusedTablesKept));
    CHECK(sourceOf(hills, 50) == held);
}

// The screen waits for it at the end of a stroke. This prints the time, for computers that nobody here has.
TEST_CASE("a table for a drawn wave is made in a moment")
{
    using Clock = std::chrono::steady_clock;
    std::vector<double> times;
    for (int wave = 0; wave < 12; ++wave) {
        DrawnWave longest{"", std::vector<std::int16_t>(DrawnWave::mostPoints)};
        for (std::size_t point = 0; point < longest.points.size(); ++point)
            longest.points[point] = static_cast<std::int16_t>((point * point + static_cast<std::size_t>(wave)) % 9'973);
        const auto start = Clock::now();
        CHECK(sourceOf(longest, 30).table);
        times.push_back(std::chrono::duration<double, std::milli>(Clock::now() - start).count());
    }
    std::ranges::sort(times);
    std::cout << "Found out: a table for the longest drawn wave takes " << times[times.size() / 2] << " ms, at most "
              << times.back() << " ms" << std::endl;
    CHECK(times[times.size() / 2] < 1000); // Only to notice a mistake. A busy computer may take its time.
}
