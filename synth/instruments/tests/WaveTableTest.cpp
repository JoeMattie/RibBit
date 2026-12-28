#include "synth/instruments/ControlTable.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <iostream>
#include <memory>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

using namespace iconsequence;

namespace {

/// The wave as its harmonics say, up to the layer's last one.
double exactPulse(double width, double phase, int harmonics)
{
    double sum = 0;
    for (int number = 1; number <= harmonics; ++number) {
        const double turn = 2 * std::numbers::pi * number;
        sum += 2 / (std::numbers::pi * number) * (std::sin(turn * phase) - std::sin(turn * (phase - width)));
    }
    return sum;
}

/// Those with a table of its own for each width.
constexpr std::array bentWaves{Waveform::sine, Waveform::triangle, Waveform::stairTriangle, Waveform::saw,
    Waveform::stairSaw, Waveform::bump, Waveform::organ, Waveform::chime, Waveform::voice, Waveform::tear, Waveform::metal};

/// The first harmonics of a loop, worked out from many places in it.
std::vector<std::complex<double>> harmonicsOf(const std::vector<double>& loop)
{
    std::vector<std::complex<double>> values(loop.begin(), loop.end());
    addUpHarmonics(values);
    return {values.begin() + 1, values.begin() + 41};
}

} // namespace

TEST_CASE("a sine wave is read exactly")
{
    const WaveTable& sine = *waveOf(Waveform::sine).table;
    for (const double loopsPerSample : {0.0001, 0.01, 0.4})
        for (double phase = 0; phase < 1; phase += 0.0123) {
            const double wanted = std::numbers::sqrt2 / 2 * std::sin(2 * std::numbers::pi * phase);
            CHECK(std::abs(static_cast<double>(sine.layerFor(loopsPerSample).at(phase)) - wanted) < 1e-6);
        }
}

TEST_CASE("many places in a wave are read at once like one after the other, to the last bit")
{
    const WaveSource organ{.table = &*waveOf(Waveform::organ).table};
    for (const WaveSource& source : {organ, pulseOf(50), pulseOf(17)})
        for (const double loopsPerSample : {0.0001, 0.01, 0.4}) {
            const WaveLayer& layer = source.table->layerFor(loopsPerSample);
            for (std::size_t count = 1; count <= WaveLayer::mostAtOnce; ++count) {
                std::vector<double> phases{0, std::nextafter(1.0, 0.0)};
                while (phases.size() < count)
                    phases.push_back(std::fmod(0.381966 * static_cast<double>(phases.size() * count), 1.0));
                phases.resize(count);
                std::vector<float> wanted, read(count);
                for (const double phase : phases)
                    wanted.push_back(source.at(layer, phase));
                source.read(layer, phases, read);
                CHECK(read == wanted);
            }
        }
}

TEST_CASE("Bump goes up and down once in the first half of its cycle, and rests in the second")
{
    for (const double percent : {50.0, 20.0}) {
        CAPTURE(percent);
        const double width = percent / 100;
        const HeldSource bump = sourceOf(Waveform::bump, percent);
        const auto at = [&](double phase) { return static_cast<double>(bump.source.table->layerFor(0).at(phase)); };
        const double rest = at((1 + width) / 2), top = at(width / 2) - rest;
        CHECK(top > 0.5);
        for (double place = 0.01; place < 1; place += 0.0123) {
            CHECK(std::abs(at(place * width) - rest - top * std::sin(std::numbers::pi * place)) < 0.001);
            CHECK(std::abs(at(width + place * (1 - width)) - rest) < 0.001);
        }
    }
}

TEST_CASE("a wave loses its high harmonics on high notes")
{
    const WaveTable& square = *waveOf(Waveform::pulse).table;
    CHECK(square.layerFor(0.001).at(0.01) > 0.4f);
    CHECK(square.layerFor(0.2).at(0.01) < 0.1f); // Only a sine wave is left.
    CHECK(square.layerFor(0.2).at(0.25) > 0.5f);
    CHECK(square.layerFor(0.449).at(0.25) > 0.5f);
}

TEST_CASE("a pulse is high for as much of its cycle as Width says, on every note")
{
    for (const double percent : {50.0, 25.0, 12.5, 6.25, 5.0, 7.0, 12.4, 33.3, 49.9}) {
        CAPTURE(percent);
        const WaveSource pulse = pulseOf(percent);
        CHECK((pulse.pulseWidth == 0) == (percent == 50 || percent == 25 || percent == 12.5 || percent == 6.25));
        for (const int harmonics : {1, 2, 5, 40, 1024}) {
            CAPTURE(harmonics);
            const WaveLayer& layer = pulse.table->layerFor(WaveTable::highestPitch / 1.031 / harmonics);
            const double middle = percent / 200; // The pulse is symmetric around it.
            const double highest = exactPulse(percent / 100, middle, harmonics);
            const double gain = static_cast<double>(pulse.at(layer, middle)) / highest;
            for (double phase = 0; phase < 1; phase += 0.0123)
                CHECK(std::abs(static_cast<double>(pulse.at(layer, phase))
                          - gain * exactPulse(percent / 100, phase, harmonics)) < 1e-4);
        }
    }
}

TEST_CASE("the pulses with a table of their own, which older songs have, are the same as those made of a saw")
{
    for (const double percent : {50.0, 25.0, 12.5, 6.25}) {
        CAPTURE(percent);
        const WaveSource old = pulseOf(percent);
        WaveSource made = pulseOf(percent - 0.0001);
        CHECK(made.table == waveOf(Waveform::saw).table.operator->());
        made.pulseWidth = percent / 100;
        for (const double loopsPerSample : {0.0001, 0.0015, 0.01, 0.1, 0.4}) {
            CAPTURE(loopsPerSample);
            const std::size_t number = old.table->layerNumberFor(loopsPerSample);
            CHECK(made.table->layerNumberFor(loopsPerSample) == number); // So one can fade into the other.
            const WaveLayer& oldLayer = old.table->layer(number);
            const WaveLayer& sawLayer = made.table->layer(number);
            for (double phase = 0; phase < 1; phase += 0.00123)
                CHECK(std::abs(old.at(oldLayer, phase) - made.at(sawLayer, phase)) < 3e-6f);
        }
    }
}

TEST_CASE("the first half of a wave takes as much of its cycle as Width says, and nothing else about it changes")
{
    constexpr std::size_t places = 65536;
    for (const Waveform waveform : bentWaves)
        for (const double percent : {5.0, 6.25, 20.0, 33.3, 49.9}) {
            CAPTURE(static_cast<int>(waveform));
            CAPTURE(percent);
            const Wave& plain = waveOf(waveform);
            const HeldSource narrow = sourceOf(waveform, percent);
            REQUIRE(narrow.source.table);
            CHECK(narrow.source.loopsPerCycle == plain.loopsPerCycle);
            std::vector<double> wanted, found;
            for (std::size_t place = 0; place < places; ++place) {
                const double phase = (static_cast<double>(place) + 0.5) / places;
                const double cycles = phase / plain.loopsPerCycle;
                const double whole = std::floor(cycles);
                const double from = (whole + bent(cycles - whole, percent / 100)) * plain.loopsPerCycle;
                wanted.push_back(static_cast<double>(plain.table->layerFor(0).at(from)));
                found.push_back(static_cast<double>(narrow.source.table->layerFor(0).at(phase)));
            }
            const auto wantedHarmonics = harmonicsOf(wanted);
            const auto foundHarmonics = harmonicsOf(found);
            double most = 0, both = 0;
            for (std::size_t number = 0; number < wantedHarmonics.size(); ++number) {
                most += std::norm(wantedHarmonics[number]);
                both += (std::conj(wantedHarmonics[number]) * foundHarmonics[number]).real();
            }
            const double gain = both / most; // Every wave is made about as loud as the others.
            CHECK(gain > 0);
            for (std::size_t number = 0; number < wantedHarmonics.size(); ++number) {
                CAPTURE(number);
                const double off = std::abs(foundHarmonics[number] - gain * wantedHarmonics[number]);
                CHECK(off < 0.002 * gain * std::sqrt(most));
            }
        }
}

TEST_CASE("half of a cycle is where Width puts it")
{
    for (const double width : {0.05, 0.2, 0.5}) {
        CHECK(bent(0, width) == 0);
        CHECK(bent(width, width) == 0.5);
        CHECK(bent(width / 2, width) == doctest::Approx(0.25));
        CHECK(bent((1 + width) / 2, width) == doctest::Approx(0.75));
    }
    for (double phase = 0; phase < 1; phase += 0.0123)
        CHECK(bent(phase, 0.5) == phase);
}

TEST_CASE("a drag through all widths keeps only a few tables")
{
    const std::vector<double> widths(controlInfo(Control::width).stops.begin(), controlInfo(Control::width).stops.end());
    std::vector<std::weak_ptr<const WaveTable>> made;
    const auto alive = [&] {
        return static_cast<std::size_t>(std::ranges::count_if(made, [](const auto& table) { return !table.expired(); }));
    };
    const HeldSource held = sourceOf(Waveform::organ, 11.1); // What a voice or a song holds stays.
    HeldSource dragged;
    std::size_t most = 0;
    for (const Waveform waveform : {Waveform::sine, Waveform::metal})
        for (const double width : widths) {
            const HeldSource next = sourceOf(waveform, width);
            if (next.table && next.table != dragged.table)
                made.push_back(next.table);
            dragged = next;
            most = std::max(most, alive());
        }
    CHECK(made.size() == 2 * (widths.size() - 1)); // 50% needs none.
    CHECK(most <= unusedTablesKept + 2); // The new one, and the one before it.
    CHECK(sourceOf(Waveform::organ, 11.1) == held);

    dragged = {};
    sourceOf(Waveform::sine, 50); // Any request lets go of what is too much.
    CHECK(alive() <= unusedTablesKept);
    CHECK(alive() > 0);
}

TEST_CASE("the tables that were used last are the ones that stay")
{
    const auto isKept = [](double percent) {
        std::weak_ptr<const WaveTable> table = sourceOf(Waveform::tear, percent).table;
        for (int other = 0; other < static_cast<int>(unusedTablesKept) - 1; ++other)
            sourceOf(Waveform::saw, 10 + other);
        sourceOf(Waveform::saw, 50);
        return !table.expired();
    };
    CHECK(isKept(20));
    std::weak_ptr<const WaveTable> table = sourceOf(Waveform::tear, 20).table;
    for (int other = 0; other < static_cast<int>(unusedTablesKept); ++other)
        sourceOf(Waveform::saw, 30 + other);
    sourceOf(Waveform::saw, 50);
    CHECK(table.expired());
}

TEST_CASE("threads may ask for widths at the same time")
{
    std::vector<std::thread> threads;
    std::array<bool, 4> isSame{};
    for (std::size_t number = 0; number < isSame.size(); ++number)
        threads.emplace_back([&isSame, number] {
            bool same = true;
            for (int width = 5; width < 25; ++width) {
                const HeldSource first = sourceOf(Waveform::triangle, width);
                same = same && first == sourceOf(Waveform::triangle, width);
            }
            isSame[number] = same;
        });
    for (std::thread& thread : threads)
        thread.join();
    for (const bool same : isSame)
        CHECK(same);
}

// The screen waits for a table while a hand drags Width. This prints the time, for computers that nobody here has.
TEST_CASE("a table for another width is made in a moment")
{
    using Clock = std::chrono::steady_clock;
    double slowest = 0;
    for (const Waveform waveform : bentWaves) {
        std::vector<double> times;
        for (int width = 0; width < 12; ++width) {
            const auto start = Clock::now();
            const HeldSource made = sourceOf(waveform, 7.7 + 3 * width);
            times.push_back(std::chrono::duration<double, std::milli>(Clock::now() - start).count());
            CHECK(made.table);
        }
        std::ranges::sort(times);
        std::cout << "Found out: a table for another width of "
                  << controlInfo(Control::waveform).choices[static_cast<std::size_t>(waveform)].id << " takes "
                  << times[times.size() / 2] << " ms, at most " << times.back() << " ms" << std::endl;
        slowest = std::max(slowest, times[times.size() / 2]);
    }
    CHECK(slowest < 1000); // Only to notice a mistake. A busy computer may take its time.
}
