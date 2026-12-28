#include "EngineSource.h"

namespace iconsequence {

void EngineSource::prepare(double sampleRate, int mostFrames)
{
    volume.prepare(sampleRate);

    // The engine takes blocks of any size, so only a new sample rate needs a fresh start. Without
    // one, even notes that are still sounding survive the change of device.
    if (juce::exactlyEqual(sampleRate, preparedRate))
        return;

    engine.prepare(sampleRate, mostFrames); // A song that plays goes on by itself.
    preparedRate = sampleRate;
}

void EngineSource::process(float* left, float* right, int frameCount, Clock::time_point askedFor) noexcept
{
    engine.process(left, right, frameCount, askedFor);
    volume.process(left, right, frameCount);
}

int EngineSource::delayFrames() const
{
    return engine.delayFrames();
}

} // namespace iconsequence
