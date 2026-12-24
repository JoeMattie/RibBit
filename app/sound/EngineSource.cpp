#include "EngineSource.h"

namespace iconsequence {

namespace {
constexpr int unheardFrames = 64;
constexpr double longestStepSeconds = 2; // The slowest tempo with the most shuffle takes less.
} // namespace

void EngineSource::prepare(double sampleRate, int mostFrames)
{
    // The engine takes blocks of any size, so only a new sample rate needs a fresh start. Without
    // one, even notes that are still sounding survive the change of device.
    if (juce::exactlyEqual(sampleRate, preparedRate))
        return;

    const auto resumeFrom = placeToResume();
    engine.prepare(sampleRate, mostFrames);
    preparedRate = sampleRate;

    if (resumeFrom)
        engine.play(*resumeFrom);
}

std::optional<PlayPosition> EngineSource::placeToResume()
{
    // Before the first prepare() nothing plays, and commands wait for the first block.
    if (preparedRate <= 0)
        return {};

    // A fresh start forgets whatever the engine has not finished yet: a waiting Stop or Play, or a
    // jump that comes when the step ends. So the old start first plays on to there, unheard.
    const auto before = engine.playhead();
    playUnheard();
    const auto isUnchanged = [&] {
        const auto now = engine.playhead();
        return now.state == PlayState::playing && before.state == PlayState::playing && now.position == before.position;
    };
    const auto mostBlocks = static_cast<int>(longestStepSeconds * preparedRate / unheardFrames);
    for (int block = 0; block < mostBlocks && isUnchanged(); ++block)
        playUnheard();

    const auto now = engine.playhead();
    return now.state == PlayState::playing ? std::optional{now.position} : std::nullopt;
}

void EngineSource::playUnheard()
{
    std::array<float, unheardFrames> left{}, right{};
    engine.process(left.data(), right.data(), unheardFrames);
}

void EngineSource::process(float* left, float* right, int frameCount) noexcept
{
    engine.process(left, right, frameCount);
}

} // namespace iconsequence
