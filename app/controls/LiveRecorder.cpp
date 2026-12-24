#include "LiveRecorder.h"

#include <chrono>

namespace iconsequence {

namespace {
constexpr int millisecondsBetweenReports = 10;
// Without a sound device the engine never catches up.
constexpr std::chrono::milliseconds longestWait{500};
} // namespace

LiveRecorder::LiveRecorder(Editor& editorToUse, LiveEngine& engineToUse) : editor(editorToUse), engine(engineToUse) {}

void LiveRecorder::setCollecting(bool shouldBeOn)
{
    shouldCollect = shouldBeOn;
    tellEngine();
}

void LiveRecorder::setOldNotes(OldNotes oldNotes)
{
    recordOptions.oldNotes = oldNotes;
    if (take)
        take->setOptions(recordOptions);
}

void LiveRecorder::begin()
{
    endNow();
    static_cast<void>(engine.takeRecorded()); // From before this take.
    take.emplace(editor, recordOptions);
    startTimer(millisecondsBetweenReports);
}

void LiveRecorder::end()
{
    if (take && !endsAtLatest)
        endsAtLatest = LiveEngine::Clock::now() + longestWait;
}

void LiveRecorder::endNow()
{
    write();
    take.reset();
    endsAtLatest.reset();
}

void LiveRecorder::tellEngine()
{
    if (engineCollects == shouldCollect)
        return;
    if (engine.setRecording(shouldCollect))
        engineCollects = shouldCollect;
    else
        startTimer(millisecondsBetweenReports);
}

void LiveRecorder::write()
{
    if (!take)
        return;
    const Status status = take->add(engine.takeRecorded(), playOptions);
    if (!status && onProblem)
        onProblem(juce::String::fromUTF8(status.error().message.c_str()));
}

void LiveRecorder::timerCallback()
{
    tellEngine();
    // Asked first, so that nothing can be reported between the last write and the end.
    const bool isOver = endsAtLatest && (hasEngineCaughtUp() || LiveEngine::Clock::now() >= *endsAtLatest);
    write();
    if (isOver)
        endNow();
    if (!take && engineCollects == shouldCollect)
        stopTimer();
}

} // namespace iconsequence
