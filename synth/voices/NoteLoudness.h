#pragma once

#include "synth/voices/Envelope.h"

#include <cstdint>

namespace iconsequence {

/// How loud a note is from one sample to the next, without making its sound. What the screen shows of a sound comes
/// from here. It runs the envelope and the Length of a Voice, and a test holds the two against each other.
///
/// Loudness goes from 0 to 1, the top of the Attack. Velocity, Volume, the LFO and the faders do not count.
class NoteLoudness {
public:
    /// Nobody hears these samples, so they can be of any length. A step is this many of them.
    NoteLoudness(const InstrumentSound& sound, double sampleRate, double framesPerStep);

    /// A glide note takes the sound over. It goes on, and the time of its Length starts again.
    void glide() { framesLeft = length; }

    /// Lets go of the note, as a stop does.
    void release() { envelope.release(); }

    /// The loudness of the next sample.
    float next();

    /// Whether a glide note that comes with the next sample can take it over.
    bool isHeld() const
    {
        const bool timeIsOver = framesLeft == 0 && isRoundedUp;
        return !timeIsOver && !envelope.isReleased() && !envelope.isFinished();
    }

    /// Whether it has died away to 60 dB down. A note that is held at a Sustain as low as that has not.
    bool hasFaded() const { return envelope.isDyingAway() && envelope.level() < faded; }

private:
    static constexpr float faded = 0.001f;

    Envelope envelope;
    std::int64_t length;     ///< The sample on which it lets itself go.
    std::int64_t framesLeft; ///< Until then.
    /// Whether the time was over before that sample. A Voice does not ask, because its samples are so short.
    bool isRoundedUp;
};

} // namespace iconsequence
