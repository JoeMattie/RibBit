#pragma once

#include "SoundSource.h"

namespace iconsequence {

// Lets a SoundOutput play the engine, and keeps a song playing across a change of device.
class EngineSource final : public SoundSource {
public:
    explicit EngineSource(LiveEngine& liveEngine) : engine(liveEngine) {}

    void prepare(double sampleRate, int mostFrames) override;
    void process(float* left, float* right, int frameCount) noexcept override;

private:
    std::optional<PlayPosition> placeToResume();
    void playUnheard();

    LiveEngine& engine;
    double preparedRate = 0;
};

} // namespace iconsequence
