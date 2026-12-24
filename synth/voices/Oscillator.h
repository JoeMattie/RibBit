#pragma once

#include "synth/instruments/WaveTable.h"
#include "synth/voices/Ramp.h"

namespace iconsequence {

/// Plays a wave table at a pitch that may move all the time.
class Oscillator {
public:
    void start(const WaveTable& table, double loopsPerSample);

    /// Slides to this pitch during a tick of this many samples. Another table than before comes in at once.
    void beginTick(const WaveTable& table, double loopsPerSample, int frames);

    float next();

private:
    double phase = 0;
    Ramp speed;

    // When the pitch needs another layer, the one before fades out during the tick.
    const WaveTable* tableInUse = nullptr;
    const WaveLayer* layer = nullptr;
    const WaveLayer* layerBefore = nullptr;
    Ramp shareOfBefore;
};

} // namespace iconsequence
