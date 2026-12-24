#pragma once

#include "synth/instruments/Choices.h"
#include "synth/voices/Ramp.h"

#include <array>

namespace iconsequence {

/// Takes away the sound above the cutoff, below it, or on both sides, by 12 dB an octave. It stays stable
/// however fast its settings move.
class Filter {
public:
    void prepare(double newSampleRate) { sampleRate = newSampleRate; }

    /// Resonance goes from 0 to 1.
    void start(FilterType type, double cutoffHertz, double resonance);

    /// Arrives at these settings after a tick of this many samples.
    void beginTick(FilterType type, double cutoffHertz, double resonance, int frames);

    double next(double in);

private:
    struct Settings {
        double tuning;
        double damping;
        double inputGain;
    };

    Settings settingsFor(double cutoffHertz, double resonance) const;

    double sampleRate = 44100;
    Ramp tuning;
    Ramp damping;
    Ramp inputGain;
    std::array<Ramp, static_cast<std::size_t>(FilterType::count)> shares; ///< How much of each type is heard.

    // What the two halves of the filter remember of the sound so far.
    double first = 0;
    double second = 0;
};

} // namespace iconsequence
