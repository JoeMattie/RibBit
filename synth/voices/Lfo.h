#pragma once

#include "synth/instruments/Choices.h"
#include "synth/instruments/LfoWave.h"
#include "synth/instruments/Random.h"
#include "synth/voices/LastResult.h"
#include "synth/voices/PlayedControls.h"
#include "synth/voices/Progress.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// Moves one thing of a voice up and down by itself, from the start of the note on.
class Lfo {
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        pitchShare = otherShare = {};
    }

    void start(const PlayedControls& controls, RandomStream randomToUse);

    /// Takes in new settings and the tempo.
    void aimAt(const PlayedControls& controls, double framesPerStep);

    /// Its jumps fall between two ticks, so that each is on its exact sample.
    int framesUntilJump() const;

    void moveOn(int frames);

    // What it does to each thing that it can move. The amount of each follows the settings smoothly.
    double semitones() const;
    double octaves() const;  ///< Of the cutoff.
    double loudness() const; ///< From 0 to 1.
    double pan() const;      ///< From -1 to 1, to be added.

private:
    using Amounts = std::array<double, static_cast<std::size_t>(LfoTarget::count)>;

    void chooseAmounts(const PlayedControls& controls);
    double shapeAt(double place) const { return lfoWave(shape, place, random); }
    double amount(LfoTarget target) const { return amounts[static_cast<std::size_t>(target)]; }

    double sampleRate = 44100;
    RandomStream random;
    Progress cycles;
    LfoShape shape = LfoShape::sine;

    // The shapes jump, so what they move follows them smoothly. A pitch can do that faster without a click.
    double valueForPitch = 0;
    double valueForOthers = 0;
    LastResult pitchShare; ///< How far they go in a tick of this length.
    LastResult otherShare;
    Amounts amounts{};
    Amounts wantedAmounts{};
};

} // namespace iconsequence
