#pragma once

#include "ListeningVolume.h"
#include "SoundSource.h"

namespace iconsequence {

// Lets a SoundOutput play the engine as loud as the person wants to hear it, and keeps a song playing across a change
// of device.
class EngineSource final : public SoundSource {
public:
    EngineSource(LiveEngine& liveEngine, ListeningVolume& volumeToUse) : engine(liveEngine), volume(volumeToUse) {}

    void prepare(double sampleRate, int mostFrames) override;
    void process(float* left, float* right, int frameCount, Clock::time_point askedFor) noexcept override;
    int delayFrames() const override;

private:
    LiveEngine& engine;
    ListeningVolume& volume;
    double preparedRate = 0;
};

} // namespace iconsequence
