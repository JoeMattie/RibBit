#include "EngineSource.h"

namespace iconsequence {

void EngineSource::prepare(double sampleRate, int mostFrames)
{
    // The engine takes blocks of any size, so only a new sample rate needs a fresh start. Without
    // one, even notes that are still sounding survive the change of device.
    if (juce::exactlyEqual(sampleRate, preparedRate))
        return;

    const auto before = engine.playhead();
    engine.prepare(sampleRate, mostFrames);
    preparedRate = sampleRate;

    if (before.state == PlayState::playing)
        engine.play(before.position);
}

void EngineSource::process(float* left, float* right, int frameCount) noexcept
{
    engine.process(left, right, frameCount);
}

} // namespace iconsequence
