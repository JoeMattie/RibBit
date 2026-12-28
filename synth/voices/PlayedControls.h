#pragma once

#include "synth/instruments/ControlTable.h"
#include "synth/voices/LastResult.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// Whether a voice takes Attack, Decay, Sustain and Release from the settings of now, or keeps those of its start.
enum class EnvelopeOf { now, start };

/// The control values that a voice plays with now. Where a jump would click, they follow the instrument's
/// settings smoothly. Each oscillator does that by itself for Tune and Fine.
class PlayedControls {
public:
    void prepare(double newSampleRate)
    {
        sampleRate = newSampleRate;
        shareOfTick = {};
    }

    void jumpTo(const OscillatorSound& sound);

    /// Takes in new settings. Times, speeds and choices apply at once, and the others begin to move there.
    void aimAt(const OscillatorSound& sound, EnvelopeOf envelope = EnvelopeOf::now);

    /// Moves on by this many samples. A changed value is 99% there after 25 ms.
    void moveOn(int frames);

    double operator[](Control control) const { return values[static_cast<std::size_t>(control)]; }

    /// The choice of a list, as one of the lists in Choices.h, Waveforms.h and Chords.h.
    template <typename Choice>
    Choice choice(Control control) const
    {
        return static_cast<Choice>(static_cast<int>((*this)[control]));
    }

private:
    double sampleRate = 44100;
    std::array<double, controlCount> values{};
    std::array<double, controlCount> wanted{};
    bool isMoving = false; ///< Whether any value is not where it is wanted.
    LastResult shareOfTick; ///< For the length of a tick.
};

} // namespace iconsequence
