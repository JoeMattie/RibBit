#pragma once

#include "synth/instruments/Chords.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Random.h"
#include "synth/voices/Oscillator.h"
#include "synth/voices/Progress.h"
#include "synth/voices/Smooth.h"

#include <array>
#include <cstdint>

namespace iconsequence {

/// What a voice sounds like before its filter: the wave, once for each note of the chord, and the sub.
class Tone {
public:
    /// Has to happen away from the sound thread.
    void prepare(double newSampleRate);

    /// A pitch is that of the note that was typed, in cycles per sample. The sub level goes from 0 to 1.
    void start(const InstrumentSound& sound, double pitch, double subLevel, RandomStream noiseToUse);

    void setSpeed(const InstrumentSound& sound, double framesPerStep);
    int framesUntilJump() const;

    /// Arrives at this pitch and sub level after a tick of this many samples.
    void beginTick(const InstrumentSound& sound, double pitch, double subLevel, int frames);
    void takeBack(int frames) { roll.move(-frames); }

    float next();

private:
    struct Gains {
        double wave;
        double sub;
    };

    Gains gainsFor(double subLevel) const;
    double ratioOf(std::size_t oscillator) const;
    float nextNoise();

    double sampleRate = 44100;
    FadedChoice<const Wave*> wave;
    FadedChoice<int> subOctave;
    Ramp waveGain;
    Ramp subGain;

    std::array<double, mostChordNotes> ratios{}; ///< Of each chord note to the typed note.
    std::size_t noteCount = 1;
    std::size_t oscillatorCount = 1;
    std::array<Oscillator, mostChordNotes> oscillators;
    Oscillator sub;
    const WaveTable* subTable = nullptr;

    // Roll plays the chord with one oscillator, one note at a time.
    bool isRolling = false;
    Progress roll;

    RandomStream noise;
    Ramp notePitch;
    double cyclesSoFar = 0;
    std::uint64_t samplesSoFar = 0;
};

} // namespace iconsequence
