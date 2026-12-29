#include "SoundAheadThread.h"

namespace iconsequence {

SoundAheadThread::SoundAheadThread(LiveEngine& liveEngine) : juce::Thread("Sound ahead"), engine(liveEngine)
{
    startThread();
}

SoundAheadThread::~SoundAheadThread()
{
    signalThreadShouldExit();
    engine.prepareSoundBackwards(false); // Or a large song would hold up the end of the app for seconds.
    stopThread(-1);
}

void SoundAheadThread::run()
{
    constexpr int millisecondsBetweenLooks = 20;
    const juce::ScopedNoDenormals noDenormals;
    while (!threadShouldExit())
        if (!engine.workOutSound())
            wait(millisecondsBetweenLooks);
}

} // namespace iconsequence
