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

    /// How high a picture shows it. The top of the Attack is 1, and a held note stays at the height of its Sustain. What
    /// falls away falls with the square root, because the exact curve would lie on the ground most of the time.
    float heightAt(double ms) const;

    /// When it is let go. Infinite without a Length, unless somebody has let go of it.
    double letGoTime() const { return letGo; }

    /// Whether a glide note that comes now can take it over. At the very end of the Length it still can.
    bool isHeldAt(double ms) const;

    /// Whether it only falls from here on, down to nothing. A held note does that when Sustain is as good as 0.
    bool isDyingAwayAt(double ms) const;

private:
    /// With a power of 1 it is exact, and with 0.5 all that falls away is its square root.
    float levelAt(double ms, double powerOfFalls) const;

    double attack;
    double decay;
    double sustain;
    double release;
    double length; ///< Infinite when it is off.
    double letGo;  ///< When the Length is over.
};

} // namespace iconsequence
