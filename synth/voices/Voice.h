#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/Envelope.h"
#include "synth/voices/Filter.h"
#include "synth/voices/Glide.h"
#include "synth/voices/Lfo.h"
#include "synth/voices/PlayedControls.h"
#include "synth/voices/Progress.h"
#include "synth/voices/Ramp.h"
#include "synth/voices/Tone.h"

#include <cstdint>

namespace iconsequence {

struct StereoSample {
    float left = 0;
    float right = 0;
};

/// The sound of one note with its chord, from its start until it has died away. Glide notes carry it on.
class Voice {
public:
    void prepare(double newSampleRate);

    /// The same seed gives the same noise.
    void start(const Note& note, const InstrumentSound& sound, std::uint64_t seed);

    /// Slides to a new note without starting again. The voice keeps its own instrument.
    void glideTo(const Note& note);

    /// Begins the fade-out.
    void release() { envelope.release(); }

    /// Ends the sound within 5 ms, without a click.
    void cutOff() { envelope.cutOff(); }

    /// Adds this voice to the block. The settings come in again each time, so a knob is heard while a note
    /// sounds, and so does the length of a step, so the voice follows the tempo. Without settings, because
    /// the instrument is gone, the voice keeps the last ones.
    void addTo(StereoBlock out, const InstrumentSound* sound, double framesPerStep);

    bool isActive() const { return active; }
    bool isHeld() const { return active && !envelope.isReleased(); }

    /// Held or fading, but not being cut off.
    bool isWhole() const { return active && !envelope.isCut(); }

    /// How much is heard of it now, whichever side it is on.
    double loudness() const;

    /// What it added to the last sample.
    StereoSample lastOutput() const { return last; }

    InstrumentNumber instrument() const { return playing; }

private:
    struct Gains {
        double left;
        double right;
    };

    void beginTick();

    /// Ends the tick here, before its time, because the notes or the tempo ask for something new.
    void endTick();

    double sweepLevel() const;
    double pitch() const;
    double cutoff() const;
    Gains sideGains() const;

    double sampleRate = 44100;
    InstrumentNumber playing{1};
    InstrumentSound settings;
    bool active = false;
    int framesLeftInTick = 0;
    double stepLength = 0; ///< In samples.
    StereoSample last;

    PlayedControls controls;
    Glide glide;
    Progress sweep; ///< At 1 it is 60 dB down.
    Lfo lfo;

    Tone tone;
    Filter filter;
    Envelope envelope;
    Ramp leftGain;
    Ramp rightGain;
};

} // namespace iconsequence
