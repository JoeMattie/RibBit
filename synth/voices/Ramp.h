#pragma once

namespace iconsequence {

/// Voices work out slow changes once in this many samples, and move in straight lines in between. These
/// ticks are counted from the start of the note, so the sound does not depend on the size of the sound
/// card's blocks. A tick is shorter where a glide begins or ends, so that both fall on their exact sample.
inline constexpr int longestTick = 16;

/// A value that moves in a straight line during each tick.
class Ramp {
public:
    void jumpTo(double value)
    {
        current = value;
        step = 0;
    }

    /// Arrives after this many samples.
    void moveTo(double target, int frames) { step = (target - current) / frames; }

    double now() const { return current; }
    double next() { return current += step; }

private:
    double current = 0;
    double step = 0;
};

} // namespace iconsequence
