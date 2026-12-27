#include "synth/engine/Metronome.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double hertz = 1200;
constexpr double hertzOnFirstStep = 1600;
constexpr float loudness = 0.3f; // About as loud as two tracks at full velocity, where 1 is full scale.
constexpr float silence = loudness / 1000;
constexpr double secondsToSilence = 0.05;

} // namespace

Metronome::Metronome(double sampleRateToUse, int mostFrames)
    : sampleRate(sampleRateToUse)
    , fading(static_cast<float>(std::pow(silence / loudness, 1 / (secondsToSilence * sampleRateToUse))))
    , samples(static_cast<std::size_t>(mostFrames))
{
}

void Metronome::beforePart(const Sequencer& sequencer, const Song& song) noexcept
{
    framesMade = 0;
    isHeard = false;
    hearStep(sequencer, 0);
    if (sequencer.state() == PlayState::playing)
        nextStep = sequencer.framesLeftInStep(song);
}

std::span<const float> Metronome::afterPart(const Sequencer& sequencer, int frameCount) noexcept
{
    hearStep(sequencer, static_cast<int>(std::min<std::int64_t>(nextStep, frameCount)));
    ringUntil(frameCount);
    return isHeard ? std::span<const float>(samples).first(static_cast<std::size_t>(frameCount))
                   : std::span<const float>();
}

/// Begins a click if the sequencer has come to a new step, which starts at this frame, and it is one that has a click.
void Metronome::hearStep(const Sequencer& sequencer, int frame) noexcept
{
    if (sequencer.stepsStarted() == stepsHeard)
        return;
    stepsHeard = sequencer.stepsStarted();
    const int step = sequencer.position().step;
    if (!on || sequencer.state() != PlayState::playing || step % stepsPerBeat != 0)
        return;
    ringUntil(frame);
    offset = last / loudness;
    level = loudness;
    turns = 0;
    turnsPerFrame = (step == 0 ? hertzOnFirstStep : hertz) / sampleRate;
}

void Metronome::ringUntil(int frame) noexcept
{
    isHeard = isHeard || (level > 0 && framesMade < frame);
    for (; framesMade < frame; ++framesMade) {
        last = level * (offset + static_cast<float>(std::sin(2 * std::numbers::pi * turns)));
        samples[static_cast<std::size_t>(framesMade)] = last;
        turns += turnsPerFrame;
        level = level > silence ? level * fading : 0;
    }
}

} // namespace iconsequence
