#pragma once

#include "synth/instruments/WaveTable.h"
#include "synth/voices/Ramp.h"

namespace iconsequence {

/// Plays a wave table at a pitch that may move all the time.
class Oscillator {
public:
    void start(const WaveTable& table, double loopsPerSample);

    /// Slides to this pitch by the end of the tick that begins now.
    void beginTick(const WaveTable& table, double loopsPerSample);

    float next();

private:
    double phase = 0;
    Ramp speed;
    double speedAimedAt = 0;

    // When the pitch needs another layer, the one before fades out during a tick.
    const WaveLayer* layer = nullptr;
    const WaveLayer* layerBefore = nullptr;
    Ramp shareOfBefore;
};

} // namespace iconsequence
