#include "synth/engine/StepTimes.h"

#include <utility>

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

void StepTimes::tell(KeptSound* listener, int numberOfSong) noexcept
{
    kept = listener;
    song = numberOfSong;
}

void StepTimes::beforePart(
    const Sequencer& sequencer, const Song& played, std::uint64_t lastCommand, bool playsKeptSound) noexcept
{
    if (sequencer.state() != PlayState::playing)
        return leaveStep(framesMade);
    const bool isOtherSound = std::exchange(current.hasKeptSound, playsKeptSound) != playsKeptSound;
    const std::int64_t end = framesMade + sequencer.framesLeftInStep(played);
    if (!isInStep || sequencer.stepsStarted() != current.visit) {
        current.run = lastCommand;
        noteStep(sequencer, framesMade, end);
    } else if (end != stepEnd || sequencer.position() != current.position ||
               sequencer.direction() != current.direction || isOtherSound || !wasSent) {
        noteChange(sequencer, end);
    }
}

void StepTimes::afterPart(const Sequencer& sequencer, const Song& played, int frameCount) noexcept
{
    framesMade += frameCount;
    if (sequencer.state() != PlayState::playing)
        leaveStep(stepEnd);
    else if (sequencer.stepsStarted() != current.visit)
        noteStep(sequencer, stepEnd, framesMade + sequencer.framesLeftInStep(played));
}

void StepTimes::leaveStep(std::int64_t frame) noexcept
{
    if (std::exchange(isInStep, false) && kept)
        kept->stop(song, frame);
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
    tellKeptSound(startFrame, sequencer.startedAnew());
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
    tellKeptSound(framesMade, false);
}

void StepTimes::send() noexcept
{
    current.end = secondsAt(stepEnd);
    wasSent = crossings.push(current);
}

void StepTimes::tellKeptSound(std::int64_t startFrame, bool startsAnew) noexcept
{
    if (!kept)
        return;
    const auto withNotes =
        current.direction == PlayDirection::forwards ? KeptSound::Use::keep : KeptSound::Use::nothing;
    kept->begin({.use = current.hasKeptSound ? KeptSound::Use::playBackwards : withNotes,
        .way = {.step = {current.column, current.position.step},
            .from = current.from,
            .to = current.to(),
            .start = startFrame,
            .end = stepEnd},
        .song = song,
        .startsAnew = startsAnew});
}

} // namespace iconsequence
