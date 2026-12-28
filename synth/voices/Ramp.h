#pragma once

namespace iconsequence {

/// Voices work out slow changes once in this many samples, and move in straight lines in between. These
/// ticks are counted from the start of the note, so the sound does not depend on the size of the sound
/// card's blocks. A tick is shorter where a glide begins or ends, so that both fall on their exact sample,
/// and where a note, a setting or the tempo changes.
///
/// The straight lines cut the corners of the curves that the smooth controls follow. When a tick is cut
/// short, the next line starts from there and not from the curve. So two voices whose ticks fall differently
/// can differ for a moment. At 44,100 samples a second, that is at most this much of full scale:
///
/// - 0.0022 while one control moves, at the default volume. Pan does the most.
/// - 0.01 while one control moves the pitch. The wave ends up a few thousandths of a cycle off, and stays so.
/// - 0.016 when the arpeggiator has jumped by an octave in a glide, for the same reason. In a long note this adds up,
///   but to less than half a cent.
/// - 0.0134, or -37 dB, while volume, pan and the wave all change at once, each by as much as it can.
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
