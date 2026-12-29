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
    clock.setHalfSpeed(old.clock.isAtHalfSpeed());
    releaseRequested = false; // Nothing sounds yet at the new sample rate.
    playedByHand = {};
    restartRequested = playState == PlayState::playing;
}

void Sequencer::play(const PlayPosition& from, RingingNotes ringing, std::optional<int> ticksLate)
{
    if (playState == PlayState::playing && ringing == RingingNotes::letGo)
        releaseRequested = true;
    startRequest = {from, ringing, ticksLate};
    jumpRequest.reset();
    waitingJump.reset();
    playedByHand = {};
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
    playedByHand = {};
    releaseRequested = true;
    playState = PlayState::stopped;
}

void Sequencer::setOptions(const PlayOptions& newOptions)
{
    options = newOptions;
    groupIsNew = true;
}

double Sequencer::stepLength(const Song& song) const
{
    return framesPerStep(song.tempo, sampleRate) * (clock.isAtHalfSpeed() ? 2 : 1);
}

void Sequencer::leaveOut(int track, std::uint32_t visit)
{
    playedByHand.at(static_cast<std::size_t>(track)).leftOut = visit;
}

void Sequencer::letGoAt(int track, std::uint32_t visit)
{
    playedByHand.at(static_cast<std::size_t>(track)).letsGo = visit;
}

void Sequencer::keepHolding(int track)
{
    playedByHand.at(static_cast<std::size_t>(track)).letsGo.reset();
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
        startClock(stepStartTick(current.step, song.shuffle));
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

Sequencer::NextStep Sequencer::nextStep(const Song& song) const
{
    const int next = stepAfterThis(song);
    return {next, static_cast<int>(stepStartTick(next, song.shuffle) - std::int64_t{next} * ticksPerStep)};
}

/// As goToNextStep() chooses it, but step 1 wherever another column would begin by itself.
int Sequencer::stepAfterThis(const Song& song) const
{
    const int next = current.step + 1;
    const auto jump = newestJump(song);
    if (!jump || !canHappen(*jump, song))
        return next < playedStepCount(playingSlots) ? next : 0;
    if (jump->step)
        return *jump->step;
    return canPlay(song, {jump->place.index, next}) ? next : 0;
}

/// Whether neither a jump nor the end of the column comes after the step that plays now.
bool Sequencer::goesOnAfterThis(const Song& song) const
{
    const auto jump = newestJump(song);
    return !(jump && canHappen(*jump, song)) && current.step + 1 < playedStepCount(playingSlots);
}

double Sequencer::ticksInColumn(const Song& song, int framesAgo) const
{
    const double ticks = clock.ticksAgo(framesAgo, song.tempo) - static_cast<double>(columnStartTick);
    return std::max(ticks, static_cast<double>(stepStartTick(current.step, song.shuffle)));
}

PlaceInPattern Sequencer::placeSince(const Song& song, int framesAgo) const
{
    return {.step = current.step,
        .nextStep = endsAfterThis(song) ? std::nullopt : std::optional(stepAfterThis(song)),
        .goesOn = goesOnAfterThis(song),
        .stretch = startedStretches,
        .shuffle = song.shuffle,
        .ticks = clock.countFrom(columnStartTick, framesAgo, song.tempo)};
}

/// Whether nothing comes after the step that plays now, as a song ends that does not repeat.
bool Sequencer::endsAfterThis(const Song& song) const
{
    if (current.step + 1 < playedStepCount(playingSlots))
        return false;
    const auto jump = newestJump(song);
    return !(jump && canHappen(*jump, song)) && !afterColumnEnd(song);
}

std::size_t Sequencer::mostEvents(int frameCount, double sampleRate)
{
    const auto steps = static_cast<std::size_t>(frameCount / shortestStep(sampleRate)) + 2;
    constexpr std::size_t releases = 3; // One of them at the end of a column in which Track Lock was switched.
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

    followSwitch(song);
    followPatterns(song);
    showPosition();
}

void Sequencer::noteJump(const Song& song)
{
    if (!jumpRequest)
        return;
    waitingJump = newestJump(song);
    jumpRequest.reset();
}

std::optional<Sequencer::Jump> Sequencer::newestJump(const Song& song) const
{
    if (!jumpRequest)
        return waitingJump;
    return Jump{placeAt(song, jumpRequest->place.value_or(-1)), jumpRequest->step};
}

/// Notices that Track Lock was switched since the last block, and takes each row over to the pattern that the switch
/// gave it.
void Sequencer::followSwitch(const Song& song)
{
    if (song.trackLockSwitch == followedSwitch)
        return;
    followedSwitch = song.trackLockSwitch;
    if (!std::exchange(wasSwitched, true))
        heardSlots = playingSlots;
    for (int row = 0; row < rowCount; ++row)
        if (rowsInPlace.test(static_cast<std::size_t>(row)))
            startPattern(row, song);
}

void Sequencer::followPatterns(const Song& song)
{
    for (int row = 0; row < rowCount; ++row) {
        const auto index = static_cast<std::size_t>(row);
        const auto& playing = playingPatterns[index];
        followPattern(row, song);
        if (!playing && !playsInOldRow(row, song))
            startPattern(row, song);
        const Pattern* pattern = patternInOrder(row, song);
        rowsInPlace.set(index, playing && pattern && pattern->identity == playing->identity);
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
        return playingSlots.setRow(row, pattern->slots);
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

const Pattern* Sequencer::playingPattern(int row, const Song& song) const
{
    const auto& playing = playingPatterns[static_cast<std::size_t>(row)];
    const Pattern* pattern = playing ? song.findPattern(playing->id) : nullptr;
    return pattern && pattern->identity == playing->identity ? pattern : nullptr;
}

/// Whether the pattern in this slot of the playing column plays in another row, because it was moved from there. One
/// that still stands in that row was repeated. After a Track Lock switch nobody can tell: Undo of the switch can have
/// put it here for a copy that plays on in another row.
bool Sequencer::playsInOldRow(int row, const Song& song) const
{
    const Pattern* pattern = patternInOrder(row, song);
    if (!pattern)
        return false;
    for (int other = 0; other < rowCount; ++other) {
        const auto& playing = playingPatterns[static_cast<std::size_t>(other)];
        const bool isRepeat = !wasSwitched && patternInOrder(other, song) == pattern;
        if (playing && playing->identity == pattern->identity && !isRepeat)
            return true;
    }
    return false;
}

/// Takes up what this slot of the playing column holds, if anything.
void Sequencer::startPattern(int row, const Song& song)
{
    const Pattern* pattern = patternInOrder(row, song);
    if (!pattern)
        return;
    playingPatterns[static_cast<std::size_t>(row)] = {pattern->id, pattern->identity, pattern->beganEmpty};
    playingSlots.setRow(row, pattern->slots);
    rowsInPlace.set(static_cast<std::size_t>(row));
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
    wasSwitched = false; // A new start is not the end of a column.
    if (!goTo(firstPlayable(song, start.from, options), song)) {
        playState = PlayState::nothingToPlay;
        if (start.ringing == RingingNotes::letGo)
            releaseAllTracks(0, events);
        return;
    }
    isNewStart = true;
    const std::int64_t inTime = std::int64_t{current.step} * ticksPerStep;
    startClock(start.ticksLate ? inTime + *start.ticksLate : stepStartTick(current.step, song.shuffle));
    playStep(song, 0, events);
}

/// So far the column has come when the clock starts.
void Sequencer::startClock(std::int64_t tickInColumn)
{
    clock.start();
    columnStartTick = -tickInColumn;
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

std::optional<Sequencer::StepAfter> Sequencer::stepAfter(const Song& song) const
{
    const auto startingAt = [](const std::optional<PlayPosition>& position, bool startsAnew) {
        return position ? std::optional(StepAfter{.position = *position, .startsAnew = startsAnew}) : std::nullopt;
    };
    if (const auto jump = newestJump(song); jump && canHappen(*jump, song)) {
        const int place = jump->place.index;
        const PlayPosition wanted{place, jump->step.value_or(current.step + 1)};
        return startingAt(jump->step || canPlay(song, wanted) ? wanted : nextPlayable(song, place, options), true);
    }
    if (current.step + 1 < playedStepCount(playingSlots))
        return StepAfter{.position = {current.place, current.step + 1}, .isInSameColumn = true};
    const auto next = afterColumnEnd(song);
    return startingAt(next, next && startsOver(*next));
}

/// False when there is nothing left to play.
bool Sequencer::goToNextStep(const Song& song)
{
    const auto next = stepAfter(song);
    if (const auto jump = std::exchange(waitingJump, std::nullopt); jump && !canHappen(*jump, song))
        jumpWasRefused = true;
    isNewStart = next && next->startsAnew;
    if (!next || !next->isInSameColumn)
        return next && goTo(next->position, song);
    ++current.step;
    return true;
}

/// Whether the whole song begins again with this step, after the end of the column that plays.
bool Sequencer::startsOver(const PlayPosition& next) const
{
    const int after = playingPlace->isGone ? playingPlace->index : playingPlace->index + 1;
    return !options.loopPattern && next.place.value_or(after) < after;
}

bool Sequencer::canHappen(const Jump& jump, const Song& song)
{
    return !jump.place.isGone && (!jump.step || canPlay(song, {jump.place.index, *jump.step}));
}

bool Sequencer::goTo(const std::optional<PlayPosition>& position, const Song& song)
{
    if (!position)
        return false;
    ++startedStretches;
    endsHeldNotes = std::exchange(wasSwitched, false);
    playingPlace = placeAt(song, position->place.value_or(-1));
    playingPatterns = {};
    playingSlots = {};
    playsByTracks = song.trackLock;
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
    const double framesNow = stepLength(song);
    for (int track = 0; track < trackCount; ++track) {
        PlayedByHand& byHand = playedByHand[static_cast<std::size_t>(track)];
        const bool isLeftOut = byHand.leftOut == startedSteps;
        const Slot slot = isLeftOut ? Slot{} : playingSlots.at({track, current.step});
        const auto* note = std::get_if<Note>(&slot);
        const bool isGlide = note && note->glide;
        if (isGlide && byHand.letsGo == startedSteps)
            byHand.letsGo = startedSteps + 1;
        else if (!isGlide && !std::holds_alternative<Empty>(slot))
            byHand.letsGo.reset();
        const bool letsGo = byHand.letsGo == startedSteps;
        if (std::holds_alternative<Stop>(slot) || (endsHeldNotes && !isLeftOut) || letsGo)
            events.push_back({frame, track, NoteRelease{}});
        if (note) {
            NoteStart start{*note, framesNow, current.step, stepsLate};
            start.note.instrument = instrumentInColumn(song, track, *note);
            events.push_back({frame, track, start});
        }
    }
    endsHeldNotes = false;
}

/// The instrument that a note of this step plays, by the mode that the column began with. A switch writes other
/// instruments into the notes, so after one each slot that had a note keeps the instrument of that one. A note that is
/// rotated, dragged or pasted onto such a slot plays it too, until the column ends.
InstrumentNumber Sequencer::instrumentInColumn(const Song& song, int track, const Note& note) const
{
    if (playsByTracks)
        return instrumentOfTrack(track);
    if (const auto* heard = std::get_if<Note>(&heardSlots.at({track, current.step})); wasSwitched && heard)
        return heard->instrument;
    return instrumentOn(song, track, note);
}

void Sequencer::end(PlayState reason, int frame, std::vector<NoteEvent>& events)
{
    playState = reason;
    waitingJump.reset();
    releaseAllTracks(frame, events);
}

} // namespace iconsequence
