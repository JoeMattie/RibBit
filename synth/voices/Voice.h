#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"
#include "synth/mix/StereoBlock.h"

namespace iconsequence {

/// One sounding pitch. A note may use several voices, as in a patch that plays a chord.
class Voice {
public:
    void prepare(double newSampleRate) { sampleRate = newSampleRate; }

    void start(const Note& note, const InstrumentSound& sound, double framesPerStep);

    /// Slides to the pitch and velocity of a new note without starting again. The voice keeps its instrument.
    void glideTo(const Note& note);

    /// Begins the fade-out.
    void release();

    /// Fades out within 5 ms, whatever the sound's own fade-out is.
    void cutOff();

    /// Falls silent at once.
    void end() { active = false; }

    /// Adds this voice to the block. The settings come in again each time, so a knob is heard while a note sounds.
    void addTo(StereoBlock out, const InstrumentSound& sound);

    bool isActive() const { return active; }
    bool isHeld() const { return active && !releasing; }
    InstrumentNumber instrument() const { return playing.instrument; }

private:
    double sampleRate = 44100;
    Note playing;
    bool active = false;
    bool releasing = false;
    bool cutting = false;
    double phase = 0;
    float fade = 0;
};

} // namespace iconsequence
