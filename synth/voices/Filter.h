#pragma once

#include "synth/instruments/Choices.h"
#include "synth/voices/LastResult.h"
#include "synth/voices/Ramp.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// Takes away the sound above the cutoff, below it, or on both sides, by 12 dB an octave. It stays stable
/// however fast its settings move.
class Filter {
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        lastTuning = {};
    }

    /// The shares say how much of each type is heard. Resonance goes from 0 to 1.
    void start(std::span<const double> typeShares, double cutoffHertz, double resonance);

    /// Arrives at these settings after a tick of this many samples.
    void beginTick(std::span<const double> typeShares, double cutoffHertz, double resonance, int frames);

    double next(double in);

    /// The same for the next samples, at most those of one tick, in their place.
    void process(std::span<double> sound);

private:
    struct Settings {
        double tuning;
        double damping;
        double inputGain;
    };

    Settings settingsFor(double cutoffHertz, double resonance);

    double sampleRate = 44100;
    LastResult lastTuning; ///< Of a cutoff.
    LastResult lastQ;      ///< Of a resonance.
    Ramp tuning;
    Ramp damping;
    Ramp inputGain;
    std::array<Ramp, static_cast<std::size_t>(FilterType::count)> shares;

    // What the two halves of the filter remember of the sound so far.
    double first = 0;
    double second = 0;
};

} // namespace iconsequence
