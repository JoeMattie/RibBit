#include "synth/instruments/WaveTable.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <iterator>
#include <numbers>
#include <utility>

namespace iconsequence {

namespace {

constexpr std::array<std::size_t, 30> harmonicsInLayer{0,  1,  2,  3,   4,   5,   6,   7,   8,   10,  13,  16,  20,  25,  32,
                                                       40, 51, 64, 81, 102, 128, 161, 203, 256, 323, 406, 512, 645, 813, WaveTable::mostHarmonics};

// More samples than strictly needed, so that reading between them adds no sound of its own.
constexpr std::size_t samplesPerHarmonic = 16;
constexpr std::size_t fewestSamples = 1024;

/// The highest sound allowed, as a share of the sample rate. Half is what the sample rate can carry.
constexpr double highestPitch = 0.45;

constexpr double roomToRise = 1.03;

constexpr double usualPower = 0.5; // Root mean square.
constexpr float highestPeak = 1.25f;

double powerOf(std::span<const Harmonic> harmonics)
{
    double sum = 0;
    for (const Harmonic& harmonic : harmonics)
        sum += (harmonic.sine * harmonic.sine + harmonic.cosine * harmonic.cosine) / 2;
    return std::sqrt(sum);
}

} // namespace

void addUpHarmonics(std::span<std::complex<double>> values)
{
    const std::size_t size = values.size();
    for (std::size_t index = 1, mirrored = 0; index < size; ++index) {
        std::size_t bit = size / 2;
        for (; mirrored & bit; bit /= 2)
            mirrored ^= bit;
        mirrored ^= bit;
        if (index < mirrored)
            std::swap(values[index], values[mirrored]);
    }
    for (std::size_t half = 1; half < size; half *= 2)
        for (std::size_t turn = 0; turn < half; ++turn) {
            const auto factor = std::polar(1.0, std::numbers::pi * static_cast<double>(turn) / static_cast<double>(half));
            for (std::size_t index = turn; index < size; index += 2 * half) {
                const std::complex<double> first = values[index];
                const std::complex<double> second = values[index + half] * factor;
                values[index] = first + second;
                values[index + half] = first - second;
            }
        }
}

WaveLayer::WaveLayer(std::span<const Harmonic> harmonics)
{
    const std::size_t count = std::bit_ceil(std::max(fewestSamples, samplesPerHarmonic * harmonics.size()));
    std::vector<std::complex<double>> values(count);
    for (std::size_t index = 0; index < harmonics.size(); ++index)
        values[index + 1] = {harmonics[index].cosine, -harmonics[index].sine};
    addUpHarmonics(values);

    size = static_cast<double>(count);
    highestSpeed = highestPitch / static_cast<double>(harmonics.size());
    samples.resize(count + 3);
    for (std::size_t index = 0; index < samples.size(); ++index)
        samples[index] = static_cast<float>(values[(index + count - 1) % count].real());
}

void WaveLayer::scale(float factor)
{
    for (float& sample : samples)
        sample *= factor;
}

float WaveLayer::peak() const
{
    float highest = 0;
    for (const float sample : samples)
        highest = std::max(highest, std::abs(sample));
    return highest;
}

WaveTable::WaveTable(std::span<const Harmonic> harmonics)
{
    const auto lowest = [&](std::size_t count) { return harmonics.first(std::min(count, harmonics.size())); };
    for (const std::size_t count : harmonicsInLayer)
        layers.emplace_back(lowest(count));

    const auto evenPower = static_cast<float>(usualPower / powerOf(lowest(mostHarmonics)));
    const float factor = std::min(evenPower, highestPeak / layers.back().peak());
    for (WaveLayer& layer : layers)
        layer.scale(factor);
}

const WaveLayer& WaveTable::layerFor(double loopsPerSample) const
{
    const auto isSafe = [=](const WaveLayer& layer) { return layer.isSafeAt(loopsPerSample * roomToRise); };
    return *std::find_if(layers.rbegin(), std::prev(layers.rend()), isSafe);
}

} // namespace iconsequence
