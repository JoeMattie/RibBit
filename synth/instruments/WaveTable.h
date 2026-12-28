#pragma once

#include "synth/instruments/Four.h"

#include <complex>
#include <cstddef>
#include <span>
#include <vector>

namespace iconsequence {

/// The share of one harmonic in a wave: a sine and a cosine of the same frequency, added together.
struct Harmonic {
    double sine = 0;
    double cosine = 0;
};

/// One loop of a wave, ready to be read at any speed.
class WaveLayer {
public:
    /// Adds up the harmonics. The first one repeats once in a loop, the second one twice, and so on.
    explicit WaveLayer(std::span<const Harmonic> harmonics);

    void scale(float factor);
    float peak() const;

    /// Whether all of its sound stays below what the sample rate can carry.
    bool isSafeAt(double loopsPerSample) const { return loopsPerSample <= highestSpeed; }

    /// `phase` is the place in the loop, from 0 up to but not including 1.
    float at(double phase) const
    {
        const double position = phase * size;
        const auto index = static_cast<std::size_t>(position);
        const auto between = static_cast<float>(position - static_cast<double>(index));
        const float* const around = samples.data() + index;
        return cubic(around[0], around[1], around[2], around[3], between);
    }

    /// The same for four places, to the last bit.
    Four at(const WavePlaces& phases) const
    {
        const WavePlaces::Parts parts = (phases * size).parts();
        const auto [before, from, to, after] = FourNeighbours::from(samples.data(), parts.whole);
        return cubic(before, from, to, after, parts.rest);
    }

private:
    /// A cubic curve through the two samples on each side.
    template <typename Value>
    static Value cubic(Value before, Value from, Value to, Value after, Value between)
    {
        const Value a = to - before / 3.0f - from * 0.5f - after / 6.0f;
        const Value b = (before + to) * 0.5f - from;
        const Value c = (after - before) / 6.0f + (from - to) * 0.5f;
        return sumWith(sumWith(sumWith(c, between, b), between, a), between, from);
    }

    double size;
    double highestSpeed; ///< In loops per sample.
    std::vector<float> samples; ///< One sample from the end of the loop, the loop, and two from its start.
};

/// A waveform that stays in tune on every note.
///
/// A digital wave with harmonics above half the sample rate gives harsh, out-of-tune sound. So the wave
/// is kept in many layers, about three to an octave, and each layer leaves out what is too high for it.
class WaveTable {
public:
    /// Enough for all sound below 20 kHz on the lowest note, even an octave down.
    static constexpr std::size_t mostHarmonics = 1024;

    /// The highest sound allowed, as a share of the sample rate. Half is what the sample rate can carry.
    static constexpr double highestPitch = 0.45;

    /// How far a pitch may rise until its layer is no longer safe, as a factor.
    static constexpr double usualRoomToRise = 1.03;

    /// Scales the wave so that all waves are about equally loud. Harmonics past the last one are ignored. A wave without
    /// any sound stays silent.
    explicit WaveTable(std::span<const Harmonic> harmonics, double roomToRise = usualRoomToRise);

    /// The number of the fullest layer that is safe at this pitch, and a little above it, so that it can still fade
    /// out while the pitch rises. Above the highest pitch no layer is safe. Tables with all harmonics and the same
    /// room to rise have the same layers.
    std::size_t layerNumberFor(double loopsPerSample) const;

    const WaveLayer& layer(std::size_t number) const { return layers[number]; }
    const WaveLayer& layerFor(double loopsPerSample) const { return layer(layerNumberFor(loopsPerSample)); }

private:
    double roomToRise;
    std::vector<WaveLayer> layers;
};

/// What makes a wave as loud as the others: they have the same power, unless the peak would get too high.
/// The power is the root mean square.
float evenGain(double power, float peak);

/// How an oscillator reads a wave.
struct WaveSource {
    const WaveTable* table = nullptr; ///< None for silence.
    double loopsPerCycle = 1;         ///< How much of the loop plays in one cycle of the note.

    /// Not 0 for a pulse that is made of a saw: the difference between two places in it, this part of the loop apart.
    double pulseWidth = 0;
    float gain = 1; ///< Only for such a pulse.

    double crunchWidth = 0.5; ///< Only for Crunch, which has no table: the part of its cycle that the first half takes.

    /// `phase` is the place in the loop, from 0 up to but not including 1. The layer is one of the table.
    float at(const WaveLayer& layer, double phase) const
    {
        if (pulseWidth == 0)
            return layer.at(phase);
        const double later = phase + (1 - pulseWidth);
        return gain * (layer.at(later < 1 ? later : later - 1) - layer.at(phase));
    }

    /// The same for four places.
    Four at(const WaveLayer& layer, const WavePlaces& phases) const
    {
        const Four value = layer.at(phases);
        return pulseWidth == 0 ? value : Four::of(gain) * (layer.at((phases + (1 - pulseWidth)).rest()) - value);
    }

    friend bool operator==(const WaveSource&, const WaveSource&) = default;
};

/// Replaces values[n] with the sum over k of values[k] * e^(2 pi i k n / size), a Fourier transform.
/// The size must be a power of two.
void addUpHarmonics(std::span<std::complex<double>> values);

} // namespace iconsequence
