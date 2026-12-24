#pragma once

namespace iconsequence {

/// Voices work out slow changes once in this many samples, counted from the start of the note, and move
/// in straight lines in between. So the sound does not depend on the size of the sound card's blocks.
inline constexpr int tickFrames = 16;

/// A value that moves in a straight line from one tick to the next.
class Ramp {
public:
    void jumpTo(double value)
    {
        current = value;
        step = 0;
    }

    /// Arrives at the end of the tick that begins now.
    void moveTo(double target) { step = (target - current) / tickFrames; }

    double next() { return current += step; }

private:
    double current = 0;
    double step = 0;
};

} // namespace iconsequence
