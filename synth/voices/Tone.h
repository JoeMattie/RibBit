#pragma once

#include "synth/instruments/Chords.h"
#include "synth/instruments/Random.h"
#include "synth/voices/Motion.h"
#include "synth/voices/Oscillator.h"
#include "synth/voices/Ramp.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace iconsequence {

/// What a voice sounds like before its filter: the wave, once for each of the pitches that sound together, and the sub.
class Tone {
public:
    /// Has to happen away from the sound thread.
    void prepare(double newSampleRate);

    void start(const Motion& motion, RandomStream noiseToUse);

    /// Arrives where the motion is after a tick of this many samples.
    void beginTick(const Motion& motion, int frames);

    /// Its next samples, at the front of `out`. What comes behind them means nothing.
    void fill(std::array<float, longestTick>& out, std::size_t frames);

private:
    WaveSource subSource(const Motion& motion) const { return {subTable, motion.loopsOfSub()}; }
    void fillWithNoise(FoursOfTick& waves, std::size_t frames, const FoursOfTick& sharesOfOld);
    void passNoise();
    float noiseNow(float shareOfOld) const;
    float crunchAt(double width) const;

    double sampleRate = 44100;
    const WaveTable* subTable = nullptr;

    std::size_t oscillatorCount = 1;
    std::array<Oscillator, Motion::mostTogether> oscillators;
    Oscillator sub;
    Ramp shareOfOldSource;
    Ramp waveGain;
    Ramp subGain;

    Wave::Kind kind = Wave::Kind::table;
    RandomStream noise;
    Ramp notePitch;
    double cyclesSoFar = 0;
    double crunchWidth = 0.5;
    double crunchWidthBefore = 0.5; ///< Of the one that fades out under it.
    std::uint64_t samplesSoFar = 0;
};

} // namespace iconsequence
