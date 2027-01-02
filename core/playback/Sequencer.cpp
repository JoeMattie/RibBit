#include "core/playback/Sequencer.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace iconsequence {

namespace {

double delayedFrame(const MusicClock::Count& count, std::int64_t ticks, NoteOffset offset)
{
    const double units = static_cast<double>(ticks * count.unitsPerTick) * offset.fraction();
    return (units - static_cast<double>(count.units)) / static_cast<double>(count.unitsPerFrame);
}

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
    clock.setDirection(heading);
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

void Sequencer::setDirection(PlayDirection wanted)
{
    heading = wanted;
    clock.setDirection(wanted);
}

void Sequencer::beginStepAgain()
{
    if (playState != PlayState::playing)
        return;
    restartRequested = true;
    isNewStart = true;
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
        startClock(tickOfEntry(current.step, song.shuffle, heading));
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
        if (delayed.any())
            playDelayed(song, static_cast<int>(std::min<std::int64_t>(due, frameCount)), events);
        if (due >= frameCount)
            break;
        moveOn(song, static_cast<int>(due), events);
    }
    clock.moveOn(frameCount, song.tempo);
}

std::int64_t Sequencer::framesLeftInStep(const Song& song) const
{
    return clock.framesUntil(
        columnStartTick + stepStartTick(lineOfExit(current.step, heading), song.shuffle), song.tempo);
}

Sequencer::NextStep Sequencer::nextStep(const Song& song) const
{
    const auto next = stepAfter(song);
    const int beginning = heading == PlayDirection::forwards ? 0 : stepCount - 1;
    const int step = next && !next->beginsColumn ? next->position.step : beginning;
    const int line = lineOfEntry(step, heading);
    return {step, static_cast<int>(stepStartTick(line, song.shuffle) - std::int64_t{line} * ticksPerStep)};
}

double Sequencer::ticksInColumn(const Song& song, int framesAgo) const
{
    const double ticks = clock.ticksAgo(framesAgo, song.tempo) - static_cast<double>(columnStartTick);
    const auto entry = static_cast<double>(tickOfEntry(current.step, song.shuffle, heading));
    return heading == PlayDirection::forwards ? std::max(ticks, entry) : std::min(ticks, entry);
}

PlaceInPattern Sequencer::placeSince(const Song& song, int framesAgo, std::span<const PatternStart> starts) const
{
    const auto startOf = [&](int place) {
        const auto index = static_cast<std::size_t>(std::max(0, place));
        return starts.empty() ? PatternStart{} : starts[std::min(index, starts.size() - 1)];
    };
    const auto next = stepAfter(song);
    // Where a pattern was that is gone now, the one stands that took its place, and begins at the same moment.
    const PatternStart start = playingPlace ? startOf(playingPlace->index) : PatternStart{};
    return {.step = current.step,
        .nextStep = next ? std::optional(next->position.step) : std::nullopt,
        .goesOn = next && next->isInSameColumn,
        .stretch = startedStretches,
        .shuffle = song.shuffle,
        .ticks = clock.countFrom(columnStartTick, framesAgo, song.tempo),
        .direction = heading,
        .start = start,
        .nextStart = next && !next->isInSameColumn ? startOf(next->position.place.value_or(0)) : start};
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
    if (!goTo(firstPlayable(song, start.from, options, heading), song)) {
        playState = PlayState::nothingToPlay;
        if (start.ringing == RingingNotes::letGo)
            releaseAllTracks(0, events);
        return;
    }
    isNewStart = true;
    const int line = lineOfEntry(current.step, heading);
    startClock(start.ticksLate ? std::int64_t{line} * ticksPerStep + *start.ticksLate
                               : stepStartTick(line, song.shuffle));
    playStep(song, 0, events);
}

/// The playhead is here when the clock starts.
void Sequencer::startClock(std::int64_t tickInColumn)
{
    clock.start();
    columnStartTick = -tickInColumn;
}

void Sequencer::moveOn(const Song& song, int frame, std::vector<NoteEvent>& events)
{
    const std::int64_t dueTick = columnStartTick + stepStartTick(lineOfExit(current.step, heading), song.shuffle);
    if (!goToNextStep(song)) {
        const bool isEndOfSong = !options.loopPattern && nextPlayable(song, 0, {});
        return end(isEndOfSong ? PlayState::songEnded : PlayState::nothingToPlay, frame, events);
    }
    columnStartTick = dueTick - tickOfEntry(current.step, song.shuffle, heading);
    playStep(song, frame, events);
}

std::optional<Sequencer::StepAfter> Sequencer::stepAfter(const Song& song) const
{
    const auto beginningAt = [](const std::optional<PlayPosition>& position, bool startsAnew) {
        return position
            ? std::optional(StepAfter{.position = *position, .startsAnew = startsAnew, .beginsColumn = true})
            : std::nullopt;
    };
    if (const auto jump = newestJump(song); jump && canHappen(*jump, song)) {
        const int place = jump->place.index;
        const int steps = playedStepCount(song, song.order[static_cast<std::size_t>(place)]);
        if (const auto step = jump->step ? jump->step : nextStepInColumn(current.step, steps, heading))
            return StepAfter{.position = {place, *step}, .startsAnew = true};
        return beginningAt(nextPlayable(song, place, options, heading), true);
    }
    if (const auto step = nextStepInColumn(current.step, playedStepCount(playingSlots), heading))
        return StepAfter{.position = {current.place, *step}, .isInSameColumn = true};
    const auto next = afterColumnEnd(song);
    return beginningAt(next, next && startsOver(*next));
}

std::span<const StepAhead> Sequencer::stepsAhead(const Song& song, int framesAgo, std::span<StepAhead> room) const
{
    if (playState != PlayState::playing)
        return {};
    const auto next = stepAfter(song);
    if (!next && delayed.none())
        return {};
    const int stepsInColumn = playedStepCount(playingSlots);
    std::optional<PlayPosition> position = delayed.any() ? current : next->position;
    bool isInColumn = delayed.any() || next->isInSameColumn;
    std::int64_t tick = columnStartTick + (delayed.any() ? tickOfEntry(current.step, song.shuffle, heading)
                                                        : stepStartTick(lineOfExit(current.step, heading), song.shuffle));
    std::size_t count = 0;
    for (; position && count < room.size(); ++count) {
        const int step = position->step;
        StepAhead& ahead = room[count];
        ahead.current = count == 0 && delayed.any();
        ahead.framesUntil = framesAgo + clock.framesUntil(tick, song.tempo);
        const auto ticks = stepStartTick(lineOfExit(step, heading), song.shuffle) - tickOfEntry(step, song.shuffle, heading);
        const auto fromEntry = clock.countFrom(tick, 0, song.tempo);
        for (int track = 0; track < trackCount; ++track) {
            const Slot& slot = isInColumn
                ? playingSlots.at({track, step})
                : slotAt(song, song.order[static_cast<std::size_t>(position->place.value())], {track, step});
            const auto index = static_cast<std::size_t>(track);
            const auto* note = std::get_if<Note>(&slot);
            ahead.notes.set(index, note && (!ahead.current || delayed.test(index)));
            ahead.offsets[index] = 0;
            if (note && note->offset.parts() != 0)
                ahead.offsets[index] = static_cast<int>(
                    std::llround(delayedFrame(fromEntry, ticks, note->offset)) + framesAgo - ahead.framesUntil);
        }
        tick += ticks;
        if (ahead.current) {
            position = next ? std::optional(next->position) : std::nullopt;
            isInColumn = next && next->isInSameColumn;
        } else if (!isInColumn) {
            position = iconsequence::nextStep(song, *position, options, heading);
        } else if (const auto after = nextStepInColumn(step, stepsInColumn, heading)) {
            position->step = *after;
        } else {
            isInColumn = false;
            position = afterColumnEnd(song);
        }
    }
    return room.first(count);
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
    current.step = next->position.step;
    return true;
}

/// Where the column stands that follows the one that plays. It may be one that the song does not have.
int Sequencer::placeAfterThis() const
{
    if (heading == PlayDirection::backwards)
        return playingPlace->index - 1;
    return playingPlace->isGone ? playingPlace->index : playingPlace->index + 1;
}

/// Whether the whole song begins again with this step, after the end of the column that plays.
bool Sequencer::startsOver(const PlayPosition& next) const
{
    const int after = placeAfterThis();
    const int place = next.place.value_or(after);
    return !options.loopPattern && (heading == PlayDirection::forwards ? place < after : place > after);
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
        return nextPlayable(song, placeAfterThis(), options, heading);
    return nextPlayableAfter(song, playingPlace->index, options, heading);
}

void Sequencer::playStep(const Song& song, int frame, std::vector<NoteEvent>& events)
{
    ++startedSteps;
    delayed.reset();
    if (isNewStart)
        lastIsGlide.reset();
    const std::int64_t tick = columnStartTick + tickOfEntry(current.step, song.shuffle, heading);
    const double stepsLate = clock.ticksMovedByRounding(tick, frame, song.tempo) / ticksPerStep;
    const double framesNow = stepLength(song);
    for (int track = 0; track < trackCount; ++track) {
        const auto index = static_cast<std::size_t>(track);
        PlayedByHand& byHand = playedByHand[index];
        const bool isLeftOut = byHand.leftOut == startedSteps;
        const Slot slot = isLeftOut ? Slot{} : playingSlots.at({track, current.step});
        const auto* note = std::get_if<Note>(&slot);
        const bool hasGlide = note && note->glide;
        const bool isGlide = heading == PlayDirection::forwards ? hasGlide : note && lastIsGlide.test(index);
        if (heading == PlayDirection::forwards || !std::holds_alternative<Empty>(slot))
            lastIsGlide.set(index, hasGlide);
        if (isGlide && byHand.letsGo == startedSteps)
            byHand.letsGo = startedSteps + 1;
        else if (!isGlide && !std::holds_alternative<Empty>(slot))
            byHand.letsGo.reset();
        const bool letsGo = byHand.letsGo == startedSteps;
        if (std::holds_alternative<Stop>(slot) || (endsHeldNotes && !isLeftOut) || letsGo)
            events.push_back({frame, track, NoteRelease{}});
        if (note && note->offset.parts() != 0) {
            delayed.set(index);
            delayedGlides.set(index, isGlide);
        } else if (note) {
            NoteStart start{*note, framesNow, current.step, stepsLate};
            start.note.glide = isGlide;
            start.note.instrument = instrumentInColumn(song, {track, stepOfSound(track)});
            events.push_back({frame, track, start});
        }
    }
    endsHeldNotes = false;
}

void Sequencer::playDelayed(const Song& song, int frames, std::vector<NoteEvent>& events)
{
    const auto entry = tickOfEntry(current.step, song.shuffle, heading);
    const auto exit = stepStartTick(lineOfExit(current.step, heading), song.shuffle);
    const auto count = clock.countFrom(columnStartTick + entry, 0, song.tempo);
    const auto first = events.size();
    for (int track = 0; track < trackCount; ++track) {
        const auto index = static_cast<std::size_t>(track);
        if (!delayed.test(index))
            continue;
        const Slot slot = playingSlots.at({track, current.step});
        const auto* note = std::get_if<Note>(&slot);
        if (!note) {
            delayed.reset(index);
            continue;
        }
        const double exact = delayedFrame(count, exit - entry, note->offset);
        const auto frame = std::max(0LL, std::llround(exact));
        if (frame >= frames)
            continue;
        delayed.reset(index);
        const double late = exact < -0.5 ? 0 : (static_cast<double>(frame) - exact) * count.perFrame() / ticksPerStep;
        NoteStart start{*note, stepLength(song), current.step, late};
        start.note.glide = delayedGlides.test(index);
        start.note.instrument = instrumentInColumn(song, {track, stepOfSound(track)});
        events.push_back({static_cast<int>(frame), track, start});
    }
    std::ranges::sort(std::span(events).subspan(first), {}, [](const NoteEvent& event) {
        return std::tuple(event.frame, event.track);
    });
}

/// The step of the note that gives the one of this step its sound. A glide note goes on with the sound of the note that
/// it glides from. Backwards it comes before that one, and so it begins with that sound.
int Sequencer::stepOfSound(int track) const
{
    int found = current.step;
    if (heading == PlayDirection::forwards)
        return found;
    for (int step = current.step; step >= 0; --step) {
        const Slot& slot = playingSlots.at({track, step});
        const auto* note = std::get_if<Note>(&slot);
        if (note)
            found = step;
        if (std::holds_alternative<Stop>(slot) || (note && !note->glide))
            break;
    }
    return found;
}

/// The instrument that the note in this slot plays, by the mode that the column began with. A switch writes other
/// instruments into the notes, so after one each slot that had a note keeps the instrument of that one. A note that is
/// rotated, dragged or pasted onto such a slot plays it too, until the column ends.
InstrumentNumber Sequencer::instrumentInColumn(const Song& song, SlotPosition at) const
{
    if (playsByTracks)
        return instrumentOfTrack(at.track);
    if (const auto* heard = std::get_if<Note>(&heardSlots.at(at)); wasSwitched && heard)
        return heard->instrument;
    return instrumentOn(song, at.track, std::get<Note>(playingSlots.at(at)));
}

void Sequencer::end(PlayState reason, int frame, std::vector<NoteEvent>& events)
{
    playState = reason;
    waitingJump.reset();
    releaseAllTracks(frame, events);
}

} // namespace iconsequence
