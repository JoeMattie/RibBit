#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/Envelope.h"
#include "synth/voices/Glide.h"
#include "synth/voices/Oscillator.h"
#include "synth/voices/PlayedControls.h"
#include "synth/voices/Ramp.h"

namespace iconsequence {

/// The sound of one note, from its start until it has died away. Glide notes carry it on.
class Voice {
public:
    void prepare(double newSampleRate);

    void start(const Note& note, const InstrumentSound& sound, double newFramesPerStep);

    /// Slides to a new note without starting again. The voice keeps its own instrument.
    void glideTo(const Note& note, double newFramesPerStep);

    /// Begins the fade-out.
    void release() { envelope.release(); }

    /// Ends the sound within 5 ms, without a click.
    void cutOff() { envelope.cutOff(); }

    /// Adds this voice to the block. The settings come in again each time, so a knob is heard while a note sounds.
    void addTo(StereoBlock out, const InstrumentSound& sound);

    bool isActive() const { return active; }
    bool isHeld() const { return active && !envelope.isReleased(); }
    bool isFading() const { return active && envelope.isReleased() && !envelope.isCut(); }
    float level() const { return envelope.level(); }
    InstrumentNumber instrument() const { return playing; }

private:
    struct Gains {
        double left;
        double right;
    };

    void beginTick(const InstrumentSound& sound);
    void followWave(const WaveTable& wanted);
    Gains gains() const;
    double loopsPerSample() const { return glide.hertz() / sampleRate; }

    double sampleRate = 44100;
    double framesPerStep = 1;
    InstrumentNumber playing{1};
    bool active = false;
    int framesLeftInTick = 0;

    PlayedControls controls;
    Glide glide;
    Envelope envelope;
    Oscillator oscillator;

    // A change of waveform is hidden by a short dip in the loudness.
    const WaveTable* wave = nullptr;
    double dip = 1;

    Ramp leftGain;
    Ramp rightGain;
};

} // namespace iconsequence
