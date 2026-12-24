#pragma once

#include "synth/instruments/WaveTable.h"
#include "synth/voices/Ramp.h"

namespace iconsequence {

/// Plays a wave table at a pitch that may move or jump all the time. A pitch is given in cycles per sample.
///
/// While the pitch is too high for the sample rate, it is silent. It gets there and back without a click.
class Oscillator {
public:
    void prepare(double sampleRate) { shortestFade = fadeSeconds * sampleRate; }

    /// Without a table it is silent, but keeps its place in the cycle.
    void start(const WaveTable* tableToPlay, double loopsInCycle, double pitch, double startCycle);

    /// Goes on with another table, in the place where that one would be if the note had started with it.
    void change(const WaveTable* tableToPlay, double loopsInCycle);

    /// Slides from one pitch to the other during a tick of this many samples.
    void beginTick(double fromPitch, double toPitch, int frames);

    float next();

private:
    bool isTooHigh(double pitch) const { return pitch * loopsPerCycle > WaveTable::highestPitch; }
    void chooseLayer(double highestPitch, int frames);

    static constexpr double fadeSeconds = 0.005;
    double shortestFade = fadeSeconds * 44100;

    const WaveTable* table = nullptr;
    double loopsPerCycle = 1;
    double cycle = 0; ///< The place in time, counted in cycles of the note. Starts again after a few.
    Ramp speed;
    Ramp loudness;
    bool isSilent = true;

    // When the pitch needs another layer, the one before fades out during the tick.
    const WaveLayer* layer = nullptr;
    const WaveLayer* layerBefore = nullptr;
    Ramp shareOfBefore;
};

} // namespace iconsequence
