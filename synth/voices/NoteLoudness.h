#pragma once

#include "synth/instruments/ControlTable.h"

namespace iconsequence {

/// How loud a note is at any moment, worked out from its settings. What the screen shows of a sound comes from here.
/// An Envelope and a HeldTime do the same for a Voice, sample by sample, and tests hold the two against each other.
///
/// Times are in milliseconds since the note began. Loudness goes from 0 to 1, the top of the Attack. Velocity, Volume,
/// the LFO and the faders do not count.
class NoteLoudness {
public:
    NoteLoudness(const InstrumentSound& sound, double msPerStep);

    /// A glide note takes the sound over. It goes on, and the time of its Length starts again.
    void glideAt(double ms) { letGo = ms + length; }

    /// Lets go of the note before its Length is over, as a stop does.
    void letGoAt(double ms) { letGo = ms; }

    float at(double ms) const;

    /// Whether a glide note that comes now can take it over. At the very end of the Length it still can.
    bool isHeldAt(double ms) const;

    /// Whether it only falls from here on, down to nothing. A held note does that when Sustain is as good as 0.
    bool isDyingAwayAt(double ms) const;

private:
    double attack;
    double decay;
    double sustain;
    double release;
    double length; ///< Infinite when it is off.
    double letGo;  ///< When the Length is over.
};

} // namespace iconsequence
