#include "synth/instruments/Waveforms.h"

#include <doctest/doctest.h>

#include <cmath>
#include <numbers>

using namespace iconsequence;

TEST_CASE("a sine wave is read exactly")
{
    const WaveTable& sine = waveTable(Waveform::sine);
    for (const double loopsPerSample : {0.0001, 0.01, 0.4})
        for (double phase = 0; phase < 1; phase += 0.0123) {
            const double wanted = std::numbers::sqrt2 / 2 * std::sin(2 * std::numbers::pi * phase);
            CHECK(std::abs(static_cast<double>(sine.layerFor(loopsPerSample).at(phase)) - wanted) < 1e-6);
        }
}

TEST_CASE("a wave loses its high harmonics on high notes, and all sound above half the sample rate")
{
    const WaveTable& square = waveTable(Waveform::square);
    CHECK(square.layerFor(0.001).at(0.01) > 0.4f);
    CHECK(square.layerFor(0.2).at(0.01) < 0.1f); // Only a sine wave is left.
    CHECK(square.layerFor(0.2).at(0.25) > 0.5f);
    CHECK(square.layerFor(0.46).at(0.25) == 0.0f);
    CHECK(square.layerFor(100).at(0.25) == 0.0f);
}
