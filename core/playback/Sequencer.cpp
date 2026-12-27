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

const Pattern* findPattern(const Song& song, Identity identity)
{
    const auto found = std::ranges::find(song.patterns, identity, &Pattern::identity);
    return found == song.patterns.end() ? nullptr : &*found;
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
    constexpr std::size_t eventsInStep = 2; // The end of a note from the column before, and a new note.
    constexpr std::size_t releases = 2;
    return (steps * eventsInStep + releases) * trackCount;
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

    if (song.trackLockSwitch != followedSwitch)
        followSplits(song);
    followedSwitch = song.trackLockSwitch;
    followPatterns(song);
    if (!isSwitchWaiting(song))
        heardSlots = playingSlots;
    showPosition();
}

void Sequencer::noteJump(const Song& song)
{
    if (const auto request = std::exchange(jumpRequest, std::nullopt))
        waitingJump = Jump{placeAt(song, request->place.value_or(-1)), request->step};
}

/// When Track Lock goes off, a row that shares its pattern with a row above gets a copy, and Undo takes it away again.
/// The row goes on with what the switch gave it, wherever that stands. What somebody put into its slot is another
/// matter: that is a change of the order.
void Sequencer::followSplits(const Song& song)
{
    for (int row = 0; row < rowCount; ++row)
        if (const auto& playing = playingPatterns[static_cast<std::size_t>(row)])
            if (const Pattern* pattern = patternAfterSwitch(row, *playing, song))
                playPattern(row, *pattern);
    for (int track = 0; track < trackCount; ++track)
        if (auto& held = heldNotes[static_cast<std::size_t>(track)])
            if (const Pattern* pattern = patternAfterSwitch(rowOf(track), *held, song))
                held = asPlaying(*pattern);
}

/// The pattern that the switches since the last song gave this row for the one that it plays, or nullptr.
const Pattern* Sequencer::patternAfterSwitch(int row, const PlayingPattern& playing, const Song& song) const
{
    const auto newCopyOf = [&](Identity original) -> const Pattern* {
        const auto copy = std::ranges::find_if(song.patterns, [&](const Pattern& pattern) {
            return pattern.split && pattern.split->from == original && pattern.split->row == row
                && std::optional(pattern.identity) > followedSwitch;
        });
        return copy == song.patterns.end() ? nullptr : &*copy;
    };
    if (const Pattern* copy = newCopyOf(playing.identity))
        return copy;
    if (!playing.split || findPattern(song, playing.identity))
        return nullptr;
    // The copy that played is gone. Either Undo took it away, or a person emptied it and took it out of the order, and
    // a new pattern has its number now.
    if (const Pattern* copy = newCopyOf(playing.split->from))
        return copy;
    const Pattern* original = findPattern(song, playing.split->from);
    const bool isFromBefore = song.trackLockSwitch.value < std::optional(playing.identity);
    return !song.findPattern(playing.id) || isFromBefore || original == patternInOrder(row, song) ? original : nullptr;
}

void Sequencer::followPatterns(const Song& song)
{
    for (int row = 0; row < rowCount; ++row) {
        followPattern(row, song);
        if (!playingPatterns[static_cast<std::size_t>(row)] && !isPlayingElsewhere(row, song))
            startPattern(row, song);
    }
}

/// Takes over what changed in the pattern that this row plays, or drops the pattern when Undo took it away.
void Sequencer::followPattern(int row, const Song& song)
{
    auto& playing = playingPatterns[static_cast<std::size_t>(row)];
    if (!playing)
        return;
    if (const Pattern* pattern = song.findPattern(playing->id); pattern && pattern->identity == playing->identity) {
        const auto holds = [&](const Column& column) { return column.holds(pattern->id); };
        playing = asPlaying(*pattern);
        playing->isSetAside = playing->beganEmpty && std::ranges::none_of(song.order, holds);
        return playingSlots.setRow(row, *pattern);
    }
    playing->split.reset(); // It went without a switch of Track Lock, so none brings the row back.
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
    // In this slot, it is what was written after Undo. A copy that a switch of Track Lock made can also have the number
    // of a pattern that Undo took out in the same block.
    const Pattern* pattern = song.findPattern(playing.id);
    const bool isReplaced = pattern && pattern->identity > playing.identity;
    return !isReplaced || song.order[static_cast<std::size_t>(playingPlace->index)].at(row) == playing.id
        || (pattern->split && !playing.isSetAside);
}

/// What this slot of the playing column holds now, or nullptr.
const Pattern* Sequencer::patternInOrder(int row, const Song& song) const
{
    if (!playingPlace || playingPlace->isGone)
        return nullptr;
    const auto& id = song.order[static_cast<std::size_t>(playingPlace->index)].at(row);
    return id ? song.findPattern(*id) : nullptr;
}

/// Whether the pattern in this slot of the playing column plays in another row, because it was moved from there. A
/// switch since the column began does not change that when it splits the two.
bool Sequencer::isPlayingElsewhere(int row, const Song& song) const
{
    const auto beforeSwitch = [&](const auto& pattern) {
        return pattern.split && std::optional(pattern.identity) > columnSwitch ? pattern.split->from : pattern.identity;
    };
    const Pattern* pattern = patternInOrder(row, song);
    return pattern && std::ranges::any_of(playingPatterns, [&](const auto& playing) {
        return playing && beforeSwitch(*playing) == beforeSwitch(*pattern);
    });
}

/// Takes up what this slot of the playing column holds, if anything.
void Sequencer::startPattern(int row, const Song& song)
{
    if (const Pattern* pattern = patternInOrder(row, song))
        playPattern(row, *pattern);
}

void Sequencer::playPattern(int row, const Pattern& pattern)
{
    playingPatterns[static_cast<std::size_t>(row)] = asPlaying(pattern);
    playingSlots.setRow(row, pattern);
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
    heldNotes = {}; // Whoever starts ends the notes from before.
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
    if (isSwitchWaiting(song))
        endNotesOutOfPlace(song);
    heldNotes = {};
    playingPlace = placeAt(song, position->place.value_or(-1));
    playingPatterns = {};
    playingSlots = {};
    columnSwitch = song.trackLockSwitch;
    playsByTracks = song.trackLock;
    for (int row = 0; row < rowCount; ++row)
        startPattern(row, song);
    heardSlots = playingSlots;
    current.step = position->step;
    showPosition();
    return true;
}

/// While a switch of Track Lock waits, Undo can take a pattern and the Stop of its note away before either is heard. So
/// the notes that began in this column end with it, unless the song still has their pattern where it plays.
void Sequencer::endNotesOutOfPlace(const Song& song)
{
    for (int track = 0; track < trackCount; ++track) {
        const auto& held = heldNotes[static_cast<std::size_t>(track)];
        const Pattern* pattern = patternInOrder(rowOf(track), song);
        const bool isInPlace = held && pattern && pattern->identity == held->identity;
        endingNotes.set(static_cast<std::size_t>(track), held && !isInPlace);
    }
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
        const auto index = static_cast<std::size_t>(track);
        const Slot& slot = playingSlots.at({track, current.step});
        if (std::holds_alternative<Stop>(slot) || endingNotes.test(index)) {
            events.push_back({frame, track, NoteRelease{}});
            heldNotes[index].reset();
        }
        if (const auto* note = std::get_if<Note>(&slot)) {
            NoteStart start{*note, stepLength, current.step, stepsLate};
            start.note.instrument = instrumentInColumn(song, track, *note);
            events.push_back({frame, track, start});
            heldNotes[index] = playingPatterns[static_cast<std::size_t>(rowOf(track))];
        }
    }
    endingNotes.reset();
}

/// The instrument that a note of this step plays, by the mode that the column began with. A switch writes other
/// instruments into the notes, so while it waits, each slot that had a note keeps the instrument of that one. A note
/// that is rotated, dragged or pasted onto such a slot plays it too, until the column ends.
InstrumentNumber Sequencer::instrumentInColumn(const Song& song, int track, const Note& note) const
{
    if (playsByTracks)
        return instrumentOfTrack(track);
    if (const auto* heard = std::get_if<Note>(&heardSlots.at({track, current.step})))
        return heard->instrument;
    return instrumentOn(song, track, note);
}

/// Whether Track Lock was switched since the column began, or Undo went past a switch, so that the next column counts
/// it.
bool Sequencer::isSwitchWaiting(const Song& song) const
{
    return song.trackLockSwitch != columnSwitch;
}

void Sequencer::end(PlayState reason, int frame, std::vector<NoteEvent>& events)
{
    playState = reason;
    waitingJump.reset();
    releaseAllTracks(frame, events);
}

} // namespace iconsequence
