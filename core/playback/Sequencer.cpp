#include "core/playback/Sequencer.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace iconsequence {

namespace {

void releaseAllTracks(int frame, std::vector<NoteEvent>& events)
{
    for (int track = 0; track < trackCount; ++track)
        events.push_back({frame, track, NoteRelease{}});
}

} // namespace

void Sequencer::carryOnFrom(const Sequencer& old)
{
    playState = old.playState;
    current = old.current;
    jumpRequest = old.jumpRequest;
    startRequest.reset();
    releaseRequested = false;
    if (playState == PlayState::playing)
        startRequest = old.startRequest.value_or(old.current);
}

void Sequencer::play(const PlayPosition& from, RingingNotes ringing)
{
    if (playState == PlayState::playing && ringing == RingingNotes::letGo)
        releaseRequested = true;
    startRequest = from;
    ringingAtStart = ringing;
    jumpRequest.reset();
    playState = PlayState::playing;
}

void Sequencer::jumpTo(const PlayPosition& to)
{
    if (playState == PlayState::playing)
        jumpRequest = to;
}

void Sequencer::stop()
{
    if (playState != PlayState::playing)
        return;
    startRequest.reset();
    jumpRequest.reset();
    releaseRequested = true;
    playState = PlayState::stopped;
}

void Sequencer::carryOutRequests(const Song& song, std::vector<NoteEvent>& events)
{
    if (std::exchange(releaseRequested, false))
        releaseAllTracks(0, events);
    if (startRequest)
        begin(song, events);
    if (playState == PlayState::playing)
        followTempo(song.tempo);
}

void Sequencer::render(const Song& song, int frameCount, std::vector<NoteEvent>& events)
{
    if (frameCount <= 0)
        return;
    carryOutRequests(song, events);
    if (playState != PlayState::playing)
        return;

    while (playState == PlayState::playing) {
        const std::int64_t framesLeft = framesLeftInStep(song);
        if (framesLeft >= frameCount)
            break;
        moveOn(song, static_cast<int>(framesLeft), events);
    }
    framesPlayed += frameCount;
}

std::int64_t Sequencer::framesLeftInStep(const Song& song) const
{
    const std::int64_t due = frameOfTick(patternStartTick + stepStartTick(current.step + 1, song.shuffle));
    return std::max(due, framesPlayed) - framesPlayed;
}

std::size_t Sequencer::mostEvents(int frameCount, double sampleRate)
{
    const double shortestStep = framesPerStep(Tempo{Tempo::highest}, sampleRate) / 2;
    const auto steps = static_cast<std::size_t>(frameCount / shortestStep) + 2;
    constexpr std::size_t releases = 2;
    return (steps + releases) * trackCount;
}

void Sequencer::begin(const Song& song, std::vector<NoteEvent>& events)
{
    const auto first = firstPlayable(song, *startRequest, options);
    startRequest.reset();
    if (!first) {
        playState = PlayState::nothingToPlay;
        if (ringingAtStart == RingingNotes::letGo)
            releaseAllTracks(0, events);
        return;
    }

    current = *first;
    framesPlayed = 0;
    patternStartTick = -stepStartTick(current.step, song.shuffle);
    steadyTempo = song.tempo;
    steadySinceFrame = 0;
    steadySinceTick = 0;
    playStep(song, 0, events);
}

void Sequencer::moveOn(const Song& song, int frame, std::vector<NoteEvent>& events)
{
    const std::int64_t dueTick = patternStartTick + stepStartTick(current.step + 1, song.shuffle);
    const auto next = takeNextPosition(song);
    if (!next) {
        const bool canPlayAgain = firstPlayable(song, startOfSong(song), {}).has_value();
        return end(canPlayAgain && !options.loopPattern ? PlayState::songEnded : PlayState::nothingToPlay, frame, events);
    }
    if (next->step != current.step + 1)
        patternStartTick = dueTick - stepStartTick(next->step, song.shuffle);
    current = *next;
    playStep(song, frame, events);
}

std::optional<PlayPosition> Sequencer::takeNextPosition(const Song& song)
{
    const auto wanted = std::exchange(jumpRequest, std::nullopt);
    return wanted && canPlay(song, *wanted) ? wanted : nextPosition(song, current, options);
}

void Sequencer::playStep(const Song& song, int frame, std::vector<NoteEvent>& events)
{
    ++startedSteps;
    const Pattern* pattern = song.findPattern(current.pattern);
    if (!pattern)
        return;
    for (int track = 0; track < trackCount; ++track) {
        const Slot& slot = pattern->at({track, current.step});
        if (const auto* note = std::get_if<Note>(&slot))
            events.push_back({frame, track, NoteStart{*note, framesPerStep(song.tempo, sampleRate), current.step}});
        else if (std::holds_alternative<Stop>(slot))
            events.push_back({frame, track, NoteRelease{}});
    }
}

void Sequencer::end(PlayState reason, int frame, std::vector<NoteEvent>& events)
{
    playState = reason;
    releaseAllTracks(frame, events);
}

void Sequencer::followTempo(Tempo tempo)
{
    if (tempo == steadyTempo)
        return;
    const auto now = static_cast<double>(framesPlayed);
    const double framesPerTick = exactFrame(1, steadyTempo, sampleRate);
    steadySinceTick += (now - steadySinceFrame) / framesPerTick;
    steadySinceFrame = now;
    steadyTempo = tempo;
}

std::int64_t Sequencer::frameOfTick(std::int64_t tick) const
{
    const double ticksSince = static_cast<double>(tick) - steadySinceTick;
    return std::llround(steadySinceFrame + exactFrame(ticksSince, steadyTempo, sampleRate));
}

} // namespace iconsequence
