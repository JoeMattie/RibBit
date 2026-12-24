#pragma once

namespace iconsequence {

// What the lists in the control table choose from, in the same order. See also Waveforms.h and Chords.h.

enum class FilterType { low, band, high, count };

enum class LfoShape {
    sine,
    ramp,   ///< Falls, then jumps back up.
    square, ///< High first.
    random, ///< A new value for each cycle.
    count
};

enum class LfoTarget { pitch, cutoff, volume, pan, count };

} // namespace iconsequence
