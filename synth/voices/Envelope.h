#pragma once

#include "synth/voices/PlayedControls.h"
#include "synth/voices/Ramp.h"

namespace iconsequence {

/// How the loudness of a note runs: up in a straight line, down to the sustain level, and away after
/// it is let go. Decay and release are 60 dB down after the time that the control shows.
///
/// Each stage is a factor of its own, so turning any control, at any moment, never makes the level jump.
class Envelope {
public:
    void prepare(double sampleRate) { framesPerMs = sampleRate / 1000; }

    void start(const PlayedControls& controls);
    void release() { released = true; }

    /// Fades out within 5 ms, whatever the settings.
    void cutOff() { cut = true; }

    /// In whole samples.
    static int longestCut(double sampleRate);

    void beginTick(const PlayedControls& controls, int frames);

    /// The level for the next sample, from 0 to 1.
    float next();

    float level() const { return current; }
    bool hasBegun() const { return rise > 0; }
    bool isReleased() const { return released || cut; }
    bool isFinished() const { return finished; }
    bool isCut() const { return cut; }

    /// Whether it only falls from here on, down to nothing. A held note does that when Sustain is as good as 0.
    bool isDyingAway() const { return isReleased() || (rise >= 1 && sustain.now() < silence); }

private:
    static constexpr double silence = 0.00001; ///< 100 dB down.

    double framesPerMs = 44.1;
    bool released = false;
    bool cut = false;
    bool finished = false;

    double rise = 0;
    double fall = 1;
    double fade = 1;
    double cutLeft = 1;
    Ramp sustain;

    double riseStep = 0;
    double fallFactor = 1;
    double fadeFactor = 1;
    float current = 0;
};

} // namespace iconsequence
