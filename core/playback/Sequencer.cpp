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
        jumpRequest = {to.place, to.step};
}

void Sequencer::jumpToPlace(int place)
{
    if (playState == PlayState::playing)
        jumpRequest = {place, std::nullopt};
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
    return clock.framesUntil(columnStartTick + stepStartTick(current.step + 1, song.shuffle), song.tempo);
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
        if (waitingJump)
            waitingJump->place = places.follow(waitingJump->place, song.order);
        if (options.group && !groupIsNew)
            options.group = places.follow(*options.group, song.order);
        places.remember(song.order);
    }
    groupIsNew = false;
    noteJump(song);

    followTrackLock(song);
    followPatterns(song);
    showPosition();
}

void Sequencer::noteJump(const Song& song)
{
    if (const auto request = std::exchange(jumpRequest, std::nullopt))
        waitingJump = Jump{placeAt(song, request->place.value_or(-1)), request->step};
}

/// Switching Track Lock off gives a row a copy of its pattern when that stands in a row above, too, and Undo takes the
/// copy away. The row goes on with what it has now, if the notes are the same. If not, somebody has changed the order
/// in this column. Then the row plays to the end as if the lock were still on, because its pattern may have got the
/// instruments of another row.
void Sequencer::followTrackLock(const Song& song)
{
    if (std::exchange(trackLock, song.trackLock) == song.trackLock)
        return;
    for (int row = 0; row < rowCount; ++row) {
        const auto index = static_cast<std::size_t>(row);
        const Pattern* pattern = patternInOrder(row, song);
        if (pattern && holdsNotesOf(row, *pattern))
            startPattern(row, song);
        const auto& playing = playingPatterns[index];
        const bool isInOrder = pattern ? playing && playing->identity == pattern->identity : !playing;
        staysLocked[index] = !song.trackLock && !isInOrder;
    }
}

void Sequencer::followPatterns(const Song& song)
{
    for (int row = 0; row < rowCount; ++row) {
        const auto index = static_cast<std::size_t>(row);
        followPattern(row, song);
        if (!playingPatterns[index] && !staysLocked[index] && !isPlayingElsewhere(row, song))
            startPattern(row, song);
    }
}

/// Takes over what changed in the pattern that this row plays, or drops the pattern when Undo took it away.
void Sequencer::followPattern(int row, const Song& song)
{
    auto& playing = playingPatterns[static_cast<std::size_t>(row)];
    if (!playing)
        return;
    const Pattern* pattern = song.findPattern(playing->id);
    if (pattern && pattern->identity == playing->identity)
        return playingSlots.setRow(row, *pattern);
    if (wasUndone(row, song)) {
        playing.reset();
        playingSlots.setRow(row, {});
    }
}

/// For a pattern that is not in the song any more: whether Undo of what made it in this column took it out.
bool Sequencer::wasUndone(int row, const Song& song) const
{
    const PlayingPattern& playing = *playingPatterns[static_cast<std::size_t>(row)];
    if (!playing.beganEmpty || !playingPlace || playingPlace->isGone)
        return false;
    // The other way out: an empty pattern that is not played loses its number to a newer one, which can stand anywhere.
    // In this slot, it is what was written after Undo.
    const Pattern* pattern = song.findPattern(playing.id);
    const bool isReplaced = pattern && pattern->identity > playing.identity;
    return !isReplaced || song.order[static_cast<std::size_t>(playingPlace->index)].at(row) == playing.id;
}

/// What this slot of the playing column holds now, or nullptr.
const Pattern* Sequencer::patternInOrder(int row, const Song& song) const
{
    if (!playingPlace || playingPlace->isGone)
        return nullptr;
    const auto& id = song.order[static_cast<std::size_t>(playingPlace->index)].at(row);
    return id ? song.findPattern(*id) : nullptr;
}

/// Whether this row plays the same as the pattern, apart from the instruments.
bool Sequencer::holdsNotesOf(int row, const Pattern& pattern) const
{
    for (int track = 0; track < tracksInPattern; ++track) {
        for (int step = 0; step < stepCount; ++step) {
            Slot here = playingSlots.at({row * tracksInPattern + track, step});
            const Slot& there = pattern.at({track, step});
            const auto* other = std::get_if<Note>(&there);
            if (auto* note = std::get_if<Note>(&here); note && other)
                note->instrument = other->instrument;
            if (here != there)
                return false;
        }
    }
    return true;
}

/// Whether the pattern in this slot of the playing column plays in another row, because it was moved from there.
bool Sequencer::isPlayingElsewhere(int row, const Song& song) const
{
    const Pattern* pattern = patternInOrder(row, song);
    return pattern && std::ranges::any_of(playingPatterns, [&](const auto& playing) {
        return playing && playing->identity == pattern->identity;
    });
}

/// Takes up what this slot of the playing column holds, if anything.
void Sequencer::startPattern(int row, const Song& song)
{
    const Pattern* pattern = patternInOrder(row, song);
    if (!pattern)
        return;
    playingPatterns[static_cast<std::size_t>(row)] = {pattern->id, pattern->identity, pattern->beganEmpty};
    playingSlots.setRow(row, *pattern);
}

void Sequencer::showPosition()
{
    current.place.reset();
    if (playingPlace && !playingPlace->isGone)
        current.place = playingPlace->index;
}

std::optional<Identity> Sequencer::playingColumn() const
{
    return playingPlace ? std::optional(playingPlace->identity) : std::nullopt;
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
    columnStartTick = -stepStartTick(current.step, song.shuffle);
}

void Sequencer::moveOn(const Song& song, int frame, std::vector<NoteEvent>& events)
{
    const int stepBefore = current.step;
    const std::int64_t dueTick = columnStartTick + stepStartTick(stepBefore + 1, song.shuffle);
    if (!goToNextStep(song)) {
        const bool isEndOfSong = !options.loopPattern && nextPlayable(song, 0, {});
        return end(isEndOfSong ? PlayState::songEnded : PlayState::nothingToPlay, frame, events);
    }
    if (current.step != stepBefore + 1)
        columnStartTick = dueTick - stepStartTick(current.step, song.shuffle);
    playStep(song, frame, events);
}

/// False when there is nothing left to play.
bool Sequencer::goToNextStep(const Song& song)
{
    if (const auto jump = std::exchange(waitingJump, std::nullopt)) {
        if (canHappen(*jump, song))
            return jump->step ? goTo(PlayPosition{jump->place.index, *jump->step}, song) : goToPlace(jump->place.index, song);
        jumpWasRefused = true;
    }
    if (current.step + 1 < playedStepCount(playingSlots)) {
        ++current.step;
        return true;
    }
    return goTo(afterColumnEnd(song), song);
}

bool Sequencer::canHappen(const Jump& jump, const Song& song)
{
    return !jump.place.isGone && (!jump.step || canPlay(song, {jump.place.index, *jump.step}));
}

bool Sequencer::goToPlace(int place, const Song& song)
{
    const PlayPosition sameStep{place, current.step + 1};
    return goTo(canPlay(song, sameStep) ? sameStep : nextPlayable(song, place, options), song);
}

bool Sequencer::goTo(const std::optional<PlayPosition>& position, const Song& song)
{
    if (!position)
        return false;
    playingPlace = placeAt(song, position->place.value_or(-1));
    playingPatterns = {};
    playingSlots = {};
    staysLocked = {};
    for (int row = 0; row < rowCount; ++row)
        startPattern(row, song);
    current.step = position->step;
    showPosition();
    return true;
}

std::optional<PlayPosition> Sequencer::afterColumnEnd(const Song& song) const
{
    if (!playingPlace)
        return std::nullopt;
    if (playingPlace->isGone)
        return nextPlayable(song, playingPlace->index, options);
    return nextPlayableAfter(song, playingPlace->index, options);
}

void Sequencer::playStep(const Song& song, int frame, std::vector<NoteEvent>& events)
{
    ++startedSteps;
    const std::int64_t tick = columnStartTick + stepStartTick(current.step, song.shuffle);
    const double stepsLate = clock.ticksMovedByRounding(tick, frame, song.tempo) / ticksPerStep;
    const double stepLength = framesPerStep(song.tempo, sampleRate);
    for (int track = 0; track < trackCount; ++track) {
        const Slot& slot = playingSlots.at({track, current.step});
        if (const auto* note = std::get_if<Note>(&slot)) {
            NoteStart start{*note, stepLength, current.step, stepsLate};
            if (song.trackLock || staysLocked[static_cast<std::size_t>(rowOf(track))])
                start.note.instrument = instrumentOfTrack(track);
            events.push_back({frame, track, start});
        } else if (std::holds_alternative<Stop>(slot)) {
            events.push_back({frame, track, NoteRelease{}});
        }
    }
}

void Sequencer::end(PlayState reason, int frame, std::vector<NoteEvent>& events)
{
    playState = reason;
    waitingJump.reset();
    releaseAllTracks(frame, events);
}

} // namespace iconsequence
