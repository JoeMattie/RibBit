#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/Envelope.h"
#include "synth/voices/Filter.h"
#include "synth/voices/Motion.h"
#include "synth/voices/Ramp.h"
#include "synth/voices/Tone.h"

#include <cstdint>

namespace iconsequence {

/// The sound of one note with its chord, from its start until it has died away. Glide notes carry it on.
class Voice {
public:
    void prepare(double newSampleRate);

    /// The same seed gives the same noise.
    void start(const Note& note, const InstrumentSound& sound, std::uint64_t seed);

    /// Slides to a new note without starting again. The voice keeps its own instrument.
    void glideTo(const Note& note);

    /// Begins the fade-out. A voice that has not been heard yet ends at once.
    void release();

    /// Ends the sound within 5 ms, without a click.
    void cutOff();

    /// Adds this voice to the block. The settings come in again each time, so a knob is heard while a note
    /// is held, and so does the length of a step, so the voice follows the tempo. While it fades out, and
    /// without settings because the instrument is gone, the voice keeps the last ones.
    void addTo(StereoBlock out, const InstrumentSound* sound, double framesPerStep);

    bool isActive() const { return active; }
    bool isHeld() const { return active && !envelope.isReleased(); }
    bool isFading() const { return active && envelope.isReleased() && !envelope.isCut(); }
    bool isCut() const { return active && envelope.isCut(); }

    /// How loud the note is now, whatever the controls make of it.
    double loudness() const { return envelope.level() * now.velocity(); }

    /// The size of the last sample that it played, on both sides together.
    float lastOutput() const { return output; }

    InstrumentNumber instrument() const { return playing; }

private:
    void beginTick();

    /// Ends the tick here, before its time, because the notes, the settings or the tempo have changed.
    void endTick();

    InstrumentNumber playing{1};
    InstrumentSound settings;
    bool active = false;
    double stepLength = 0; ///< In samples.
    float output = 0;

    int framesInTick = 0;
    int framesLeftInTick = 0;
    Motion now; ///< At the end of the tick.
    Motion atTickStart;

    Tone tone;
    Filter filter;
    Envelope envelope;
    Ramp leftGain;
    Ramp rightGain;
};

} // namespace iconsequence
