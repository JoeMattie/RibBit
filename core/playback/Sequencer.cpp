#include "core/playback/Sequencer.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

void releaseAllTracks(int frame, std::vector<NoteEvent>& events)
{
    for (int track = 0; track < trackCount; ++track)
        events.push_back({frame, track, NoteRelease{}});
}

/// A place that is not in the song counts as gone.
FollowedPlace placeAt(const Song& song, int index)
{
    if (index < 0 || index >= static_cast<int>(song.order.size()))
        return {Identity(), index, true};
    return {song.order[index].identity, index};
}

} // namespace

void Sequencer::carryOnFrom(const Sequencer& old)
{
    const double ownSampleRate = sampleRate;
    *this = old;
    sampleRate = ownSampleRate;
    clock = MusicClock(sampleRate);
    releaseRequested = false; // Nothing sounds yet at the new sample rate.
    restartRequested = playState == PlayState::playing;
}

void Sequencer::play(const PlayPosition& from, RingingNotes ringing)
{
    if (playState == PlayState::playing && ringing == RingingNotes::letGo)
        releaseRequested = true;
    startRequest = {from, ringing};
    jumpRequest.reset();
    waitingJump.reset();
    playState = PlayState::playing;
}

void Sequencer::jumpTo(const PlayPosition& to)
{
    if (playState == PlayState::playing)
        jumpRequest = {to, to.orderIndex};
}

void Sequencer::jumpToPlace(int orderIndex)
{
    if (playState == PlayState::playing)
        jumpRequest = {std::nullopt, orderIndex};
}

void Sequencer::stop()
{
    if (playState != PlayState::playing)
        return;
    startRequest.reset();
    jumpRequest.reset();
    waitingJump.reset();
    releaseRequested = true;
    playState = PlayState::stopped;
}

void Sequencer::setOptions(const PlayOptions& newOptions)
{
    options = newOptions;
    groupIsNew = true;
}

bool Sequencer::takeRefusedJump()
{
    return std::exchange(jumpWasRefused, false);
}

void Sequencer::carryOutRequests(const Song& song, std::vector<NoteEvent>& events)
{
    followEdits(song);
    if (std::exchange(releaseRequested, false))
        releaseAllTracks(0, events);
    const bool restarts = std::exchange(restartRequested, false) && playState == PlayState::playing;
    if (startRequest) {
        begin(song, events);
    } else if (restarts) {
        startClock(song);
        playStep(song, 0, events);
    }
}

void Sequencer::render(const Song& song, int frameCount, std::vector<NoteEvent>& events)
{
    if (frameCount <= 0)
        return;
    carryOutRequests(song, events);
    if (playState != PlayState::playing)
        return;

    while (playState == PlayState::playing) {
        const std::int64_t due = framesLeftInStep(song);
        if (due >= frameCount)
            break;
        moveOn(song, static_cast<int>(due), events);
    }
    clock.moveOn(frameCount, song.tempo);
}

std::int64_t Sequencer::framesLeftInStep(const Song& song) const
{
    return clock.framesUntil(patternStartTick + stepStartTick(current.step + 1, song.shuffle), song.tempo);
}

std::size_t Sequencer::mostEvents(int frameCount, double sampleRate)
{
    const auto steps = static_cast<std::size_t>(frameCount / shortestStep(sampleRate)) + 2;
    constexpr std::size_t releases = 2;
    return (steps + releases) * trackCount;
}

double Sequencer::shortestStep(double sampleRate)
{
    return framesPerStep(Tempo{Tempo::highest}, sampleRate) / 2;
}

void Sequencer::followEdits(const Song& song)
{
    if (!places.isUpToDate(song.order)) {
        if (playingPlace)
            playingPlace = places.follow(*playingPlace, song.order);
        if (waitingJump && waitingJump->place)
            waitingJump->place = places.follow(*waitingJump->place, song.order);
        if (options.group && !groupIsNew)
            options.group = places.follow(*options.group, song.order);
        places.remember(song.order);
    }
    groupIsNew = false;
    noteJump(song);

    const Pattern* pattern = song.findPattern(playingPattern.id);
    if (pattern && pattern->identity == playingPattern.identity)
        playingPattern = *pattern;
    showPosition(song);
}

void Sequencer::noteJump(const Song& song)
{
    const auto request = std::exchange(jumpRequest, std::nullopt);
    if (!request)
        return;
    waitingJump = Jump{request->toStep, std::nullopt, std::nullopt};
    if (request->orderIndex)
        waitingJump->place = placeAt(song, *request->orderIndex);
    if (request->toStep)
        if (const Pattern* pattern = song.findPattern(request->toStep->pattern))
            waitingJump->pattern = pattern->identity;
}

void Sequencer::showPosition(const Song& song)
{
    const Pattern* pattern = song.findPattern(playingPattern.id);
    const bool isInSong = pattern && pattern->identity == playingPattern.identity;
    current.pattern = isInSong ? playingPattern.id : PatternId{};
    current.orderIndex.reset();
    if (playingPlace && !playingPlace->isGone)
        current.orderIndex = playingPlace->index;
}

void Sequencer::begin(const Song& song, std::vector<NoteEvent>& events)
{
    const StartRequest start = *std::exchange(startRequest, std::nullopt);
    if (!goTo(firstPlayable(song, start.from, options), song)) {
        playState = PlayState::nothingToPlay;
        if (start.ringing == RingingNotes::letGo)
            releaseAllTracks(0, events);
        return;
    }
    startClock(song);
    playStep(song, 0, events);
}

void Sequencer::startClock(const Song& song)
{
    clock.start();
    patternStartTick = -stepStartTick(current.step, song.shuffle);
}

void Sequencer::moveOn(const Song& song, int frame, std::vector<NoteEvent>& events)
{
    const int stepBefore = current.step;
    const std::int64_t dueTick = patternStartTick + stepStartTick(stepBefore + 1, song.shuffle);
    if (!goToNextStep(song)) {
        const bool isEndOfSong = playingPlace && !options.loopPattern && nextPlayable(song, 0, {});
        return end(isEndOfSong ? PlayState::songEnded : PlayState::nothingToPlay, frame, events);
    }
    if (current.step != stepBefore + 1)
        patternStartTick = dueTick - stepStartTick(current.step, song.shuffle);
    playStep(song, frame, events);
}

/// False when there is nothing left to play.
bool Sequencer::goToNextStep(const Song& song)
{
    if (const auto jump = std::exchange(waitingJump, std::nullopt)) {
        if (canHappen(*jump, song))
            return jump->toStep ? goToStep(*jump, song) : goToPlace(jump->place->index, song);
        jumpWasRefused = true;
    }
    if (current.step + 1 < playedStepCount(playingPattern)) {
        ++current.step;
        return true;
    }
    return goTo(afterPatternEnd(song), song);
}

bool Sequencer::canHappen(const Jump& jump, const Song& song)
{
    if (jump.place && jump.place->isGone)
        return false;
    if (!jump.toStep)
        return true;
    const Pattern* pattern = song.findPattern(jump.toStep->pattern);
    return pattern && jump.pattern == pattern->identity && canPlay(song, *jump.toStep);
}

bool Sequencer::goToStep(const Jump& jump, const Song& song)
{
    PlayPosition to = *jump.toStep;
    if (jump.place)
        to.orderIndex = jump.place->index;
    return goTo(to, song);
}

bool Sequencer::goToPlace(int orderIndex, const Song& song)
{
    const PlayPosition sameStep{song.order[orderIndex], orderIndex, current.step + 1};
    return goTo(canPlay(song, sameStep) ? sameStep : nextPlayable(song, orderIndex, options), song);
}

bool Sequencer::goTo(const std::optional<PlayPosition>& position, const Song& song)
{
    if (!position)
        return false;
    playingPattern = *song.findPattern(position->pattern);
    playingPlace.reset();
    if (position->orderIndex)
        playingPlace = placeAt(song, *position->orderIndex);
    current.step = position->step;
    showPosition(song);
    return true;
}

std::optional<PlayPosition> Sequencer::afterPatternEnd(const Song& song) const
{
    if (!playingPlace)
        return firstPlayable(song, {playingPattern.id, std::nullopt, 0}, options);
    if (playingPlace->isGone)
        return nextPlayable(song, playingPlace->index, options);
    return nextPlayableAfter(song, playingPlace->index, options);
}

void Sequencer::playStep(const Song& song, int frame, std::vector<NoteEvent>& events)
{
    ++startedSteps;
    const std::int64_t tick = patternStartTick + stepStartTick(current.step, song.shuffle);
    const double stepsLate = clock.ticksMovedByRounding(tick, frame, song.tempo) / ticksPerStep;
    const double stepLength = framesPerStep(song.tempo, sampleRate);
    for (int track = 0; track < trackCount; ++track) {
        const Slot& slot = playingPattern.at({track, current.step});
        if (const auto* note = std::get_if<Note>(&slot))
            events.push_back({frame, track, NoteStart{*note, stepLength, current.step, stepsLate}});
        else if (std::holds_alternative<Stop>(slot))
            events.push_back({frame, track, NoteRelease{}});
    }
}

void Sequencer::end(PlayState reason, int frame, std::vector<NoteEvent>& events)
{
    playState = reason;
    waitingJump.reset();
    releaseAllTracks(frame, events);
}

} // namespace iconsequence
