#pragma once

#include "synth/instruments/ControlTable.h"

#include <array>

namespace iconsequence {

/// The control values that a voice plays with now. They follow the instrument's settings smoothly,
/// because a jump would click. Choices have nothing in between, so read those from the InstrumentSound.
class PlayedControls {
public:
    void prepare(double newSampleRate) { sampleRate = newSampleRate; }

    void jumpTo(const InstrumentSound& sound);

    /// Moves on by one tick. A changed value is 99% there after 25 ms.
    void follow(const InstrumentSound& sound, int frames);

    double operator[](Control control) const { return values[static_cast<std::size_t>(control)]; }

private:
    double sampleRate = 44100;
    std::array<double, controlCount> values{};
};

} // namespace iconsequence
