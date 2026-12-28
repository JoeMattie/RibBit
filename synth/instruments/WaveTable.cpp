#include "synth/instruments/WaveTable.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>
#include <utility>

namespace iconsequence {

namespace {

constexpr std::array<std::size_t, 29> harmonicsInLayer{1,  2,  3,   4,   5,   6,   7,   8,   10,  13,  16,  20,  25,  32,
                                                       40, 51, 64, 81, 102, 128, 161, 203, 256, 323, 406, 512, 645, 813, WaveTable::mostHarmonics};

// More samples than strictly needed, so that reading between them adds no sound of its own.
constexpr std::size_t samplesPerHarmonic = 16;
constexpr std::size_t fewestSamples = 1024;

constexpr double usualPower = 0.5; // Root mean square.
constexpr float highestPeak = 1.25f;

double powerOf(std::span<const Harmonic> harmonics)
{
    double sum = 0;
    for (const Harmonic& harmonic : harmonics)
        sum += (harmonic.sine * harmonic.sine + harmonic.cosine * harmonic.cosine) / 2;
    return std::sqrt(sum);
}

/// Half a turn around the circle, in this many steps.
std::vector<std::complex<double>> halfTurn(std::size_t steps)
{
    std::vector<std::complex<double>> points(steps);
    for (std::size_t step = 0; step < steps; ++step)
        points[step] = std::polar(1.0, std::numbers::pi * static_cast<double>(step) / static_cast<double>(steps));
    return points;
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
    const std::vector<std::complex<double>> turns = halfTurn(size / 2);
    for (std::size_t half = 1; half < size; half *= 2)
        for (std::size_t start = 0; start < size; start += 2 * half)
            for (std::size_t turn = 0; turn < half; ++turn) {
                std::complex<double>& low = values[start + turn];
                std::complex<double>& high = values[start + turn + half];
                const std::complex<double> first = low;
                const std::complex<double> second = high * turns[turn * (size / 2 / half)];
                low = first + second;
                high = first - second;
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
    highestSpeed = WaveTable::highestPitch / static_cast<double>(harmonics.size());
    samples.resize(count + 3);
    for (std::size_t index = 0; index < samples.size(); ++index)
        samples[index] = static_cast<float>(values[(index + count - 1) % count].real());
}

void WaveLayer::read(std::span<const double> phases, std::span<float> values) const
{
    // One step after the other for all places, so that the processor can do several of them at a time.
    std::array<int, mostAtOnce> indices;
    std::array<float, mostAtOnce> between, before, from, to, after;
    const std::size_t count = phases.size();
    for (std::size_t place = 0; place < count; ++place) {
        const double position = phases[place] * size;
        indices[place] = static_cast<int>(position);
        between[place] = static_cast<float>(position - static_cast<double>(indices[place]));
    }
    for (std::size_t place = 0; place < count; ++place) {
        const float* const around = samples.data() + indices[place];
        before[place] = around[0];
        from[place] = around[1];
        to[place] = around[2];
        after[place] = around[3];
    }
    for (std::size_t place = 0; place < count; ++place)
        values[place] = cubic(before[place], from[place], to[place], after[place], between[place]);
}

void WaveSource::read(const WaveLayer& layer, std::span<const double> phases, std::span<float> values) const
{
    layer.read(phases, values);
    if (pulseWidth == 0)
        return;
    std::array<double, WaveLayer::mostAtOnce> later;
    std::array<float, WaveLayer::mostAtOnce> ends;
    const std::size_t count = phases.size();
    for (std::size_t place = 0; place < count; ++place) {
        const double phase = phases[place] + (1 - pulseWidth);
        later[place] = phase < 1 ? phase : phase - 1;
    }
    layer.read(std::span(later).first(count), std::span(ends).first(count));
    for (std::size_t place = 0; place < count; ++place)
        values[place] = gain * (ends[place] - values[place]);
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

WaveTable::WaveTable(std::span<const Harmonic> harmonics, double room) : roomToRise(room)
{
    const auto lowest = [&](std::size_t count) { return harmonics.first(std::min(count, harmonics.size())); };
    for (const std::size_t count : harmonicsInLayer)
        layers.emplace_back(lowest(count));

    const float factor = evenGain(powerOf(lowest(mostHarmonics)), layers.back().peak());
    for (WaveLayer& layer : layers)
        layer.scale(factor);
}

std::size_t WaveTable::layerNumberFor(double loopsPerSample) const
{
    std::size_t number = layers.size() - 1;
    while (number > 0 && !layers[number].isSafeAt(loopsPerSample * roomToRise))
        --number;
    return number;
}

float evenGain(double power, float peak)
{
    return std::min(static_cast<float>(usualPower / power), highestPeak / peak);
}

} // namespace iconsequence
