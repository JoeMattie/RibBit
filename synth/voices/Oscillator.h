#pragma once

#include "synth/instruments/WaveTable.h"
#include "synth/voices/Ramp.h"

namespace iconsequence {

/// Plays a wave table at a pitch and a loudness that may move all the time. A pitch is given in cycles of
/// the note per sample. While it is silent it keeps its place in the wave.
class Oscillator {
public:
    /// What it plays from now on, or no table for silence.
    struct Source {
        const WaveTable* table = nullptr;
        double loopsPerCycle = 1;

        friend bool operator==(const Source&, const Source&) = default;
    };

    void start(const Source& newSource, double pitch, double loudness, double startCycle);

    /// Arrives at this pitch and loudness after a tick of this many samples. Another source comes in at
    /// once, in the place where it would be if the note had started with it.
    void beginTick(const Source& newSource, double pitch, double loudness, int frames);

    float next();

private:
    void jumpTo(const Source& newSource, double pitch, double loudness);
    void chooseLayer(double highestPitch, int frames);

    Source source;
    double cycle = 0; ///< The place in time, counted in cycles of the note. Starts again after a few.
    Ramp speed;
    Ramp level;
    bool isSilent = true;

    // When the pitch needs another layer, the one before fades out during the tick.
    const WaveLayer* layer = nullptr;
    const WaveLayer* layerBefore = nullptr;
    Ramp shareOfBefore;
};

} // namespace iconsequence
