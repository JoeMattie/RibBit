#include "EngineSource.h"

namespace iconsequence {

void EngineSource::prepare(double sampleRate, int mostFrames)
{
    // The engine takes blocks of any size, so only a new sample rate needs a fresh start. Without
    // one, even notes that are still sounding survive the change of device.
    if (juce::exactlyEqual(sampleRate, preparedRate))
        return;

    carryOutWaitingCommands();
    const auto before = engine.playhead();
    engine.prepare(sampleRate, mostFrames);
    preparedRate = sampleRate;

    if (before.state == PlayState::playing)
        engine.play(before.position);
}

void EngineSource::carryOutWaitingCommands()
{
    // A Stop or a jump that the engine has not reached yet must count, and must not be undone by the
    // play() above, which would come after it. One frame, which nobody hears, is enough for that.
    // Before the first prepare() there is nothing to resume, and the commands wait for the first block.
    if (preparedRate > 0) {
        float left = 0, right = 0;
        engine.process(&left, &right, 1);
    }
}

void EngineSource::process(float* left, float* right, int frameCount) noexcept
{
    engine.process(left, right, frameCount);
}

} // namespace iconsequence
