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

/// Where a place is that a request names. Without an identity, the index counts in this song.
FollowedPlace findPlace(const Song& song, int index, const std::optional<Identity>& identity)
{
    if (identity) {
        const auto found = std::ranges::find(song.order, *identity, &SongPlace::identity);
        if (found == song.order.end())
            return {*identity, index, true};
        return {*identity, static_cast<int>(found - song.order.begin())};
    }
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
    releaseRequested = false; // Nothing sounds yet at the new sample rate.
    restartRequested = playState == PlayState::playing;
}

void Sequencer::play(const PlayPosition& from, std::optional<Identity> fromPlace, RingingNotes ringing)
{
    if (playState == PlayState::playing && ringing == RingingNotes::letGo)
        releaseRequested = true;
    startRequest = {from, fromPlace, ringing};
    jumpRequest.reset();
    waitingJump.reset();
    playState = PlayState::playing;
}

void Sequencer::jumpTo(const PlayPosition& to, std::optional<Identity> toPlace)
{
    if (playState == PlayState::playing)
        jumpRequest = {to, to.orderIndex, toPlace};
}

void Sequencer::jumpToPlace(int orderIndex, std::optional<Identity> toPlace)
{
    if (playState == PlayState::playing)
        jumpRequest = {std::nullopt, orderIndex, toPlace};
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

    followTempo(song.tempo);
    const std::int64_t blockEnd = framesPlayed + frameCount;
    while (playState == PlayState::playing) {
        const std::int64_t due = frameOfTick(patternStartTick + stepStartTick(current.step + 1, song.shuffle));
        if (due >= blockEnd)
            break;
        moveOn(song, static_cast<int>(std::max(due, framesPlayed) - framesPlayed), events);
    }
    framesPlayed = blockEnd;
}

std::size_t Sequencer::mostEvents(int frameCount, double sampleRate)
{
    const double shortestStep = framesPerStep(Tempo{Tempo::highest}, sampleRate) / 2;
    const auto steps = static_cast<std::size_t>(frameCount / shortestStep) + 2;
    constexpr std::size_t releases = 2;
    return (steps + releases) * trackCount;
}

void Sequencer::followEdits(const Song& song)
{
    if (!places.isUpToDate(song.order)) {
        if (playingPlace)
            playingPlace = places.follow(*playingPlace, song.order);
        if (waitingJump && waitingJump->place)
            waitingJump->place = places.follow(*waitingJump->place, song.order);
        if (options.group && !groupIsNew)
            places.follow(*options.group, song.order);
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
        waitingJump->place = findPlace(song, *request->orderIndex, request->identity);
    const bool wasNeverInSong = waitingJump->place && waitingJump->place->isGone && !request->identity;
    if (wasNeverInSong) {
        waitingJump.reset();
        jumpWasRefused = true;
        return;
    }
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
    PlayPosition from = startRequest->from;
    if (from.orderIndex)
        from.orderIndex = findPlace(song, *from.orderIndex, startRequest->place).index;
    const bool letsGo = startRequest->ringing == RingingNotes::letGo;
    startRequest.reset();
    if (!goTo(firstPlayable(song, from, options), song)) {
        playState = PlayState::nothingToPlay;
        if (letsGo)
            releaseAllTracks(0, events);
        return;
    }
    startClock(song);
    playStep(song, 0, events);
}

void Sequencer::startClock(const Song& song)
{
    framesPlayed = 0;
    patternStartTick = -stepStartTick(current.step, song.shuffle);
    steadyTempo = song.tempo;
    steadySinceFrame = 0;
    steadySinceTick = 0;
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
        if (!jump->toStep)
            return goToPlace(*jump->place, song);
        if (goToStep(*jump, song))
            return true;
        jumpWasRefused = true;
    }
    if (current.step + 1 < playedStepCount(playingPattern)) {
        ++current.step;
        return true;
    }
    return goTo(afterPatternEnd(song), song);
}

/// False when the step cannot play.
bool Sequencer::goToStep(const Jump& jump, const Song& song)
{
    const Pattern* pattern = song.findPattern(jump.toStep->pattern);
    if (!pattern || jump.pattern != pattern->identity || !canPlay(song, *jump.toStep))
        return false;
    goTo(jump.toStep, song);
    playingPlace = jump.place;
    showPosition(song);
    return true;
}

bool Sequencer::goToPlace(const FollowedPlace& place, const Song& song)
{
    if (!place.isGone) {
        const PlayPosition sameStep{song.order[place.index], place.index, current.step + 1};
        if (canPlay(song, sameStep))
            return goTo(sameStep, song);
    }
    return goTo(nextPlayable(song, place.index, options), song);
}

bool Sequencer::goTo(const std::optional<PlayPosition>& position, const Song& song)
{
    if (!position)
        return false;
    playingPattern = *song.findPattern(position->pattern);
    playingPlace.reset();
    if (position->orderIndex)
        playingPlace = findPlace(song, *position->orderIndex, std::nullopt);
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

void Sequencer::playStep(const Song& song, int frame, std::vector<NoteEvent>& events) const
{
    for (int track = 0; track < trackCount; ++track) {
        const Slot& slot = playingPattern.at({track, current.step});
        if (const auto* note = std::get_if<Note>(&slot))
            events.push_back({frame, track, NoteStart{*note, framesPerStep(song.tempo, sampleRate), current.step}});
        else if (std::holds_alternative<Empty>(slot))
            events.push_back({frame, track, NoteRelease{}});
    }
}

void Sequencer::end(PlayState reason, int frame, std::vector<NoteEvent>& events)
{
    playState = reason;
    waitingJump.reset();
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
    // A tick exactly halfway between two frames takes the later one. After a tempo change, rounding errors
    // of about a billionth of a frame could tip it over. The next nearest case is a 448,000th away.
    constexpr double roundingError = 1e-6;
    const double ticksSince = static_cast<double>(tick) - steadySinceTick;
    return std::llround(steadySinceFrame + exactFrame(ticksSince, steadyTempo, sampleRate) + roundingError);
}

} // namespace iconsequence
