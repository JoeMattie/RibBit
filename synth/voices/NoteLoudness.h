#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// How loud a note is at any moment, worked out from its settings. What the screen shows of a sound comes from here.
/// An Envelope and a HeldTime do the same for a Voice, sample by sample, and tests hold the two against each other.
///
/// Times are in milliseconds since the note began. Loudness goes from 0 to 1, the top of the Attack. Of several
/// oscillators, the loudest one counts. Velocity, Volume, the LFO and the faders do not count.
///
/// A note whose pitches take turns goes on until somebody lets go of it. It rises like its first pitch, and stays as
/// loud as each of them gets. So neither the fall of a pitch nor a gap after it shows. When it began with a glide from
/// a plain note, its first pitch is as loud as that note was.
class NoteLoudness {
public:
    /// One pitch, whatever the arpeggiator does.
    NoteLoudness(const InstrumentSound& sound, double msPerStep);
    NoteLoudness(const InstrumentSound& sound, const Note& note, double msPerStep);

    /// A glide note takes the sound over. It goes on, and the time of its Length starts again.
    void glideAt(double ms);

    /// The same with the pitches of that note, for the sound with which this began. False when nothing is held any more
    /// that could go on with it. Then it starts like any other note.
    bool glideTo(const Note& next, const InstrumentSound& sound, double ms);

    /// Length automation changes the deadline of a held pitch without restarting it.
    void followLength(const InstrumentSound& sound, double msPerStep, double ms);

    /// Lets go of the note before its Length is over, as a stop does.
    void letGoAt(double ms);

    float at(double ms) const;

    /// How high a picture shows it. The top of the Attack is 1, and a held note stays at the height of its Sustain. What
    /// falls away falls with the square root, because the exact curve would lie on the ground most of the time.
    float heightAt(double ms) const;

    /// When it is let go, and of several oscillators the last one. Infinite without a Length, unless somebody has let go
    /// of it.
    double letGoTime() const;

    /// Whether a glide note that comes now can take it over. At the very end of the Length it still can.
    bool isHeldAt(double ms) const;

    /// Whether it only falls from here on, down to nothing. A held note does that when Sustain is as good as 0.
    bool isDyingAwayAt(double ms) const;

private:
    /// The same for one oscillator.
    struct Part {
        double attack = 0;
        double decay = 0;
        double sustain = 0;
        double release = 0;
        double length = 0; ///< Infinite when it is off.
        double letGo = 0;  ///< When the Length is over.

        /// With a power of 1 it is exact, and with 0.5 all that falls away is its square root.
        float levelAt(double ms, double powerOfFalls) const;
        bool isHeldAt(double ms) const;
        bool isDyingAwayAt(double ms) const;
    };

    template <typename Level>
    float loudest(Level levelOf) const;
    float loudestAt(double ms, double powerOfFalls) const;

    double turnAt(double ms) const;

    /// From here on, this is the pitch that plays then.
    void endRunAt(double ms);

    std::span<const Part> parts() const { return std::span(allParts).first(partCount); }
    std::span<Part> parts() { return std::span(allParts).first(partCount); }

    std::array<Part, mostOscillators> allParts;
    std::size_t partCount = 0;
    double started = 0; ///< The times of the parts count from here.
    bool isRun = false; ///< Whether pitches take turns, and nobody has let go of them.
    double runStarted = 0;
    double msPerPitch = 0;
    double turnOfLetGo = 0; ///< The pitch of the run that ends at the letGo of the parts. Others have the whole Length.
};

} // namespace iconsequence
