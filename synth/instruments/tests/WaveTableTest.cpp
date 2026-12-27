#include "synth/instruments/Waveforms.h"

#include <doctest/doctest.h>

#include <cmath>
#include <numbers>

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
