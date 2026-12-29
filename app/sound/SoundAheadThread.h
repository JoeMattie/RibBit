#pragma once

namespace iconsequence {

/// Works out what LiveEngine::playSoundBackwards() needs, for as long as this lives.
class SoundAheadThread final : private juce::Thread {
public:
    explicit SoundAheadThread(LiveEngine&);
    ~SoundAheadThread() override;

private:
    void run() override;

    LiveEngine& engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundAheadThread)
};

} // namespace iconsequence
