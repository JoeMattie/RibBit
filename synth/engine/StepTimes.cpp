#include "synth/engine/StepTimes.h"

namespace iconsequence {

double StepCrossing::placeAt(double time) const
{
    if (time >= end)
        return to();
    if (time <= start)
        return from;
    return from + (to() - from) * (time - start) / (end - start);
}

void StepTimes::prepare(double newSampleRate)
{
    secondsBefore = secondsMade();
    framesMade = 0;
    sampleRate = newSampleRate;
    isInStep = false;
}

void StepTimes::countWith(const StepTimes& other) noexcept
{
    secondsBefore = other.secondsBefore;
    framesMade = other.framesMade;
}

void StepTimes::beforePart(const Sequencer& sequencer, const Song& song, std::uint64_t lastCommand) noexcept
{
    const bool isPlaying = sequencer.state() == PlayState::playing;
    if (!isPlaying) {
        isInStep = false;
        return;
    }
    const std::int64_t end = framesMade + sequencer.framesLeftInStep(song);
    if (!isInStep || sequencer.stepsStarted() != current.visit) {
        current.run = lastCommand;
        noteStep(sequencer, framesMade, end);
    } else if (end != stepEnd || sequencer.position() != current.position ||
               sequencer.direction() != current.direction || !wasSent) {
        noteChange(sequencer, end);
    }
}

void StepTimes::afterPart(const Sequencer& sequencer, const Song& song, int frameCount) noexcept
{
    framesMade += frameCount;
    if (sequencer.state() != PlayState::playing)
        isInStep = false;
    else if (sequencer.stepsStarted() != current.visit)
        noteStep(sequencer, stepEnd, framesMade + sequencer.framesLeftInStep(song));
}

void StepTimes::noteStep(const Sequencer& sequencer, std::int64_t startFrame, std::int64_t endFrame) noexcept
{
    isInStep = true;
    current.visit = sequencer.stepsStarted();
    stepEnd = endFrame;
    current.position = sequencer.position();
    const auto column = sequencer.playingColumn();
    current.column = column ? column->tag() : 0;
    current.direction = sequencer.direction();
    current.from = 1 - current.to();
    current.start = secondsAt(startFrame);
    send();
}

/// The step goes on from where it is now. It ends at another time or at its other edge, has moved in the playing order,
/// or the screen has not heard of it.
void StepTimes::noteChange(const Sequencer& sequencer, std::int64_t endFrame) noexcept
{
    const double now = secondsMade();
    current.from = current.placeAt(now);
    current.direction = sequencer.direction();
    current.start = now;
    current.position = sequencer.position();
    stepEnd = endFrame;
    send();
}

void StepTimes::send() noexcept
{
    current.end = secondsAt(stepEnd);
    wasSent = crossings.push(current);
}

} // namespace iconsequence
