#pragma once

#include "synth/instruments/Choices.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Random.h"
#include "synth/voices/Progress.h"

#include <array>

namespace iconsequence {

/// Moves one thing of a voice up and down by itself, from the start of the note on.
class Lfo {
public:
    void prepare(double newSampleRate) { sampleRate = newSampleRate; }

    void start(const InstrumentSound& sound, RandomStream randomToUse);

    void setSpeed(const InstrumentSound& sound, double framesPerStep);

    /// Its jumps fall between two ticks, so that each is on its exact sample.
    int framesUntilJump(const InstrumentSound& sound) const;

    void move(const InstrumentSound& sound, int frames);
    void takeBack(int frames) { cycles.move(-frames); }

    // What it does to each thing that it can move. The amount of each follows the settings smoothly.
    double semitones() const;
    double octaves() const;  ///< Of the cutoff.
    double loudness() const; ///< From 0 to 1.
    double pan() const;      ///< From -1 to 1, to be added.

private:
    double shapeAt(LfoShape shape, double place) const;
    double amount(LfoTarget target) const { return amounts[static_cast<std::size_t>(target)]; }

    double sampleRate = 44100;
    RandomStream random;
    Progress cycles;
    double value = 0;
    std::array<double, static_cast<std::size_t>(LfoTarget::count)> amounts{};
};

} // namespace iconsequence
