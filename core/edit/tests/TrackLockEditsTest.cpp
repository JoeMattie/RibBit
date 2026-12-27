// Switching Instrument Track Lock Mode in the middle of a column changes only which instruments play. The notes and
// stops are those of the same song without the mode, step by step.

#include "core/edit/tests/TrackLockCases.h"
#include "core/playback/Sequencer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second.

/// A note, or a stop when there is none.
std::string eventText(int step, int track, const Note* note)
{
    const std::string where = "step " + std::to_string(step) + " track " + std::to_string(track);
    if (!note)
        return where + " stop";
    return where + " pitch " + std::to_string(note->pitch.value()) + " instrument "
        + std::to_string(note->instrument.value()) + (note->glide ? " glide" : "");
}

const Note* noteOf(const NoteEvent& event)
{
    const auto* start = std::get_if<NoteStart>(&event.action);
    return start ? &start->note : nullptr;
}

/// Tells which pattern a note comes from. It gives each pattern a number and plays the song with the numbers as notes.
class PatternNumbers {
public:
    Song asNotes(Song song)
    {
        for (Pattern& pattern : song.patterns) {
            const int number = numberOf(pattern);
            for (TrackSlots& track : pattern.slots)
                for (Slot& slot : track)
                    if (std::holds_alternative<Note>(slot))
                        slot = Note{.pitch = Pitch{Pitch::lowest + number % 80}, .velocity = Velocity{1 + number / 80}};
        }
        return song;
    }

    /// The id alone is not enough, because a pattern that is gone gives it to a new one.
    int numberOf(const Pattern& pattern)
    {
        const int next = static_cast<int>(numbers.size());
        return numbers.try_emplace(std::pair{pattern.id, pattern.identity}, next).first->second;
    }

    static int numberIn(const Note& note)
    {
        return note.pitch.value() - Pitch::lowest + 80 * (note.velocity.value() - 1);
    }

private:
    std::map<std::pair<PatternId, Identity>, int> numbers;
};

/// Plays the song of an editor and, beside it, the same song without the mode, and compares them after each block. The
/// song may play at most one step in a block.
class ComparedPlayback {
public:
    explicit ComparedPlayback(Song song, const PlayOptions& options = {}) : editor{std::move(song)}
    {
        for (Sequencer* sequencer : {&played, &plain, &numbers})
            sequencer->setOptions(options);
    }

    void play(const PlayPosition& from)
    {
        for (Sequencer* sequencer : {&played, &plain, &numbers})
            sequencer->play(from);
        isNewColumn = true;
        held = {};
    }

    void jumpTo(const PlayPosition& to)
    {
        for (Sequencer* sequencer : {&played, &plain, &numbers})
            sequencer->jumpTo(to);
        isNewColumn = true;
    }

    void jumpToPlace(int place)
    {
        for (Sequencer* sequencer : {&played, &plain, &numbers})
            sequencer->jumpToPlace(place);
        isNewColumn = true;
    }

    void render(int frames)
    {
        noticeSong();
        const Sequencer before = plain;
        std::vector<NoteEvent> events;
        std::vector<NoteEvent> plainEvents;
        std::vector<NoteEvent> numberEvents;
        played.render(editor.song(), frames, events);
        plain.render(plainSong, frames, plainEvents);
        numbers.render(numberSong, frames, numberEvents);
        REQUIRE(played.state() == plain.state());
        REQUIRE(played.position() == plain.position());
        if (isPlaying())
            REQUIRE(played.framesLeftInStep(editor.song()) == plain.framesLeftInStep(plainSong));

        std::array<bool, trackCount> ends{};
        if (plain.stepsStarted() != before.stepsStarted()) {
            const bool goesOn = plain.position().step == before.position().step + 1
                && plain.playingColumn() == before.playingColumn();
            if (plain.takeRefusedJump() ? !goesOn : isNewColumn || !goesOn) {
                ends = tracksThatEnd(before.playingColumn());
                beginColumn();
            }
            isNewColumn = false;
        }

        std::vector<std::string> heard;
        for (const NoteEvent& event : events)
            heard.push_back(eventText(step(), event.track, noteOf(event)));
        REQUIRE(heard == expected(plainEvents, ends));

        for (const NoteEvent& event : numberEvents) {
            const Note* number = noteOf(event);
            held.at(event.track) = number ? std::optional(PatternNumbers::numberIn(*number)) : std::nullopt;
        }
    }

    bool isPlaying() const { return played.state() == PlayState::playing; }
    int step() const { return played.position().step; }
    std::optional<int> place() const { return played.position().place; }

    Editor editor;
    // How often it met what the tests are about.
    int columns = 0;
    int notesWithOldInstrument = 0;
    int notesEndedWithColumn = 0; ///< Where nothing else ends them in that step.

private:
    bool isWaiting() const { return editor.song().trackLockSwitch != columnSwitch; }

    void noticeSong()
    {
        if (seen == editor.snapshot())
            return;
        const bool wasWaiting = seen && seen->trackLockSwitch != columnSwitch;
        if (isWaiting() && !wasWaiting && seen)
            rememberInstruments();
        seen = editor.snapshot();
        plainSong = withoutTrackLock.of(*seen);
        numberSong = patternNumbers.asNotes(plainSong);
    }

    /// Plays the rest of the column as it was before the switch, also what stands behind a Pattern Break: Undo can take
    /// the break away.
    void rememberInstruments()
    {
        oldInstruments.clear();
        for (Pattern& pattern : plainSong.patterns)
            for (TrackSlots& track : pattern.slots)
                std::ranges::replace(track, Slot{PatternBreak{}}, Slot{Empty{}});
        Sequencer rest = plain;
        rest.jumpToPlace(-1); // Goes nowhere, and takes the place of a jump that waits.
        const auto column = rest.playingColumn();
        for (int last = rest.position().step;;) {
            std::vector<NoteEvent> events;
            rest.render(plainSong, stepFrames, events);
            if (rest.state() != PlayState::playing || rest.playingColumn() != column || rest.position().step <= last)
                return;
            last = rest.position().step;
            for (const NoteEvent& event : events)
                if (const Note* note = noteOf(event))
                    oldInstruments.insert_or_assign(std::pair{event.track, last}, note->instrument);
        }
    }

    /// While a switch waits, the held notes whose pattern does not stand in its place any more end with the column.
    std::array<bool, trackCount> tracksThatEnd(const std::optional<Identity>& endedColumn)
    {
        std::array<bool, trackCount> ends{};
        const auto column = std::ranges::find_if(
            plainSong.order, [&](const Column& other) { return other.identity == endedColumn; });
        for (int track = 0; track < trackCount; ++track) {
            const auto id = column == plainSong.order.end() ? std::nullopt : column->at(rowOf(track));
            const bool isInPlace = id && held.at(track) == patternNumbers.numberOf(*plainSong.findPattern(*id));
            ends.at(track) = isWaiting() && beganInColumn.at(track) && held.at(track) && !isInPlace;
        }
        return ends;
    }

    void beginColumn()
    {
        ++columns;
        columnSwitch = editor.song().trackLockSwitch;
        columnIsLocked = editor.song().trackLock;
        beganInColumn = {};
        oldInstruments.clear();
    }

    std::vector<std::string> expected(
        const std::vector<NoteEvent>& plainEvents, const std::array<bool, trackCount>& ends)
    {
        std::vector<std::string> texts;
        for (int track = 0; track < trackCount; ++track) {
            const auto event = std::ranges::find(plainEvents, track, &NoteEvent::track);
            const Note* plainNote = event == plainEvents.end() ? nullptr : noteOf(*event);
            const bool hasStop = event != plainEvents.end() && !plainNote;
            if (hasStop || ends.at(track))
                texts.push_back(eventText(step(), track, nullptr));
            if (plainNote) {
                Note note = *plainNote;
                note.instrument = instrumentOf(track, note);
                texts.push_back(eventText(step(), track, &note));
            }
            if (event != plainEvents.end())
                beganInColumn.at(track) = plainNote != nullptr;
            notesEndedWithColumn += ends.at(track) && event == plainEvents.end() ? 1 : 0;
        }
        return texts;
    }

    InstrumentNumber instrumentOf(int track, const Note& note)
    {
        if (columnIsLocked)
            return instrumentOfTrack(track);
        if (const auto old = oldInstruments.find({track, step()}); isWaiting() && old != oldInstruments.end()) {
            ++notesWithOldInstrument;
            return old->second;
        }
        return instrumentOn(editor.song(), track, note);
    }

    Sequencer played{48000};
    Sequencer plain{48000};
    Sequencer numbers{48000}; ///< Plays the song of patternNumbers.
    PatternNumbers patternNumbers;
    WithoutTrackLock withoutTrackLock;
    std::shared_ptr<const Song> seen;
    Song plainSong;
    Song numberSong;

    bool isNewColumn = false;
    std::optional<Identity> columnSwitch;
    bool columnIsLocked = false;
    std::array<std::optional<int>, trackCount> held{}; ///< The number of the pattern whose note each track holds.
    std::array<bool, trackCount> beganInColumn{};
    /// Of the notes before the switch, by track and step.
    std::map<std::pair<int, int>, InstrumentNumber> oldInstruments;
};

/// Makes the same choices on every computer, so a failure can be repeated from its seed.
class Dice {
public:
    explicit Dice(unsigned seed) : generator(seed) {}

    int between(int lowest, int highest)
    {
        return lowest + static_cast<int>(generator() % static_cast<unsigned>(highest - lowest + 1));
    }
    bool oneIn(int chances) { return between(1, chances) == 1; }

private:
    std::mt19937 generator;
};

Slot anySlot(Dice& dice)
{
    switch (dice.between(0, 4)) {
    case 0: return Empty{};
    case 1:
    case 2: return Stop{};
    default:
        return Note{.pitch = Pitch{dice.between(40, 80)},
            .instrument = InstrumentNumber{dice.between(1, trackCount)},
            .glide = dice.oneIn(3)};
    }
}

/// Four columns of thinly written patterns. Patterns 0 to 3 stand in any row, and each of the others in one row.
Song sessionSong(Dice& dice)
{
    std::vector<Pattern> patterns;
    for (int number = 0; number < 12; ++number) {
        Pattern& pattern = patterns.emplace_back(Pattern{.id = patternWithNumber(number)});
        for (TrackSlots& track : pattern.slots)
            for (Slot& slot : track)
                if (dice.oneIn(7))
                    slot = anySlot(dice);
    }
    std::vector<Column> order(4);
    for (Column& column : order)
        for (int row = 0; row < rowCount; ++row)
            if (row == 0 || !dice.oneIn(4))
                column.at(row) =
                    patternWithNumber(dice.oneIn(2) ? dice.between(0, 3) : 4 + 4 * dice.between(0, 1) + row);
    return lock_cases::song(patterns, order);
}

/// Whether this pattern stands in no other row, or is not in the song yet. Then no switch makes a copy of it, and none
/// has. Patterns 0 to 3 can come back into another row with Undo.
bool isOnlyForRow(int row, PatternId id, const Song& song)
{
    if (shownNumber(id) < rowCount)
        return false;
    const auto isInOtherRow = [&](const Column& column) {
        return std::ranges::count(column.patterns, std::optional(id)) > (column.at(row) == id ? 1 : 0);
    };
    if (std::ranges::any_of(song.order, isInOtherRow))
        return false;
    const Pattern* pattern = song.findPattern(id);
    return !pattern || (!pattern->split && std::ranges::none_of(song.patterns, [&](const Pattern& other) {
        return other.split && other.split->from == pattern->identity;
    }));
}

/// Whether a copy of the switch would take the place of an empty pattern. The same song without the mode still has that
/// one.
bool wouldReplaceEmptyPattern(const Song& song)
{
    return std::ranges::any_of(song.patterns, [&](const Pattern& pattern) {
        return pattern.slots == Pattern{}.slots
            && std::ranges::none_of(song.order, [&](const Column& column) { return column.holds(pattern.id); });
    });
}

/// Something that a person does near the step that plays. A pattern of several rows never goes into a row by hand, or
/// out of one: the written-out cases cover that.
Act anyAct(Dice& dice, const ComparedPlayback& playback)
{
    const Song& song = playback.editor.song();
    const int last = static_cast<int>(song.order.size()) - 1;
    const auto anyPlace = [&] { return dice.between(0, last); };
    const int place = dice.oneIn(4) ? anyPlace() : std::min(playback.place().value_or(0), last);
    const int track = dice.between(0, trackCount - 1);
    const int row = rowOf(track);
    const int step = std::min(playback.step() + dice.between(0, 7), stepCount - 1);
    const Column& column = song.order.at(static_cast<std::size_t>(place));
    const int otherPlace = anyPlace();
    const Column& other = song.order.at(static_cast<std::size_t>(otherPlace));
    const PatternId mine = column.at(row).value_or(patternWithNumber(4 + row));
    const PatternId wanted = other.at(row).value_or(patternWithNumber(4 + row));
    const bool mayChangeOrder = isOnlyForRow(row, mine, song) && isOnlyForRow(row, wanted, song);

    switch (dice.between(0, 19)) {
    case 0:
    case 1:
    case 2:
        if (!song.trackLock)
            return switchTrackLockOn({});
        if (!wouldReplaceEmptyPattern(song))
            return switchTrackLockOff();
        [[fallthrough]];
    case 3:
    case 4:
    case 5:
    case 6: return UndoOne{};
    case 7:
    case 8: return RedoOne{};
    case 9:
        if (mayChangeOrder)
            return removeFromColumn({place, row});
        [[fallthrough]];
    case 10:
        if (mayChangeOrder)
            return setInOrder({place, row}, wanted);
        [[fallthrough]];
    case 11: return dice.oneIn(2) || last > 6 ? removeFromOrder(place) : insertInOrder(place, other);
    case 12: return moveInOrder(place, anyPlace());
    case 13:
        if (mayChangeOrder)
            return movePattern({place, row}, {otherPlace, row});
        [[fallthrough]];
    case 14: return dice.oneIn(2) ? addPatternIn({place, row}) : copyColumn(place);
    case 15: return copyPatternTo({otherPlace, row}, {place, row}, CopyOfPattern::withNewNumber);
    case 16: return rotateSlots(place, SlotRect::wholeTrack(track), dice.between(-3, 3));
    case 17:
        if (dice.oneIn(3) && isOnlyForRow(row, mine, song))
            return removePattern(mine);
        [[fallthrough]];
    default: return setSlot(place, {track, step}, dice.oneIn(20) ? Slot{PatternBreak{}} : anySlot(dice));
    }
}

/// Like carryOut(), but it may be refused, and there may be nothing to undo.
void tryOut(const Act& act, Editor& editor)
{
    if (const auto* command = std::get_if<Command>(&act))
        static_cast<void>(editor.apply(*command));
    else if (std::holds_alternative<UndoOne>(act))
        editor.undo();
    else
        editor.redo();
}

} // namespace

TEST_CASE("after a Track Lock switch a column plays the notes and stops of the same song without the mode")
{
    for (const TrackLockCase& lockCase : trackLockCases()) {
        for (const bool inOneBlock : {true, false}) {
            CAPTURE(lockCase.name);
            CAPTURE(inOneBlock);
            ComparedPlayback playback{lockCase.song};
            for (const Act& act : lockCase.before)
                carryOut(act, playback.editor);
            playback.play({lockCase.place, 0});
            playThrough(lockCase, playback.editor, inOneBlock, [&](int frames, int) { playback.render(frames); });
            int ended = 0;
            for (int track = 0; track < trackCount; ++track)
                ended += endsWithColumn(lockCase, track, inOneBlock) ? 1 : 0;
            CHECK(playback.notesEndedWithColumn == ended);
        }
    }
}

TEST_CASE("with any edits, Undo, Redo, jumps and Track Lock switches, a song plays the notes and stops of the one without the mode")
{
    int columns = 0;
    int notesWithOldInstrument = 0;
    int notesEndedWithColumn = 0;
    for (unsigned seed = 0; seed < 50; ++seed) {
        CAPTURE(seed);
        Dice dice{seed};
        const bool inOneBlock = dice.oneIn(2);
        ComparedPlayback playback{sessionSong(dice), {.loopPattern = dice.oneIn(4)}};
        for (int act = dice.between(0, 6); act > 0; --act)
            tryOut(anyAct(dice, playback), playback.editor);
        playback.play({0, dice.between(0, stepCount - 1)});
        playback.render(1);
        for (int turn = 0; turn < 250 && playback.isPlaying(); ++turn) {
            CAPTURE(turn);
            for (int act = dice.oneIn(3) ? dice.between(1, 6) : 0; act > 0; --act) {
                tryOut(anyAct(dice, playback), playback.editor);
                if (!inOneBlock)
                    playback.render(1);
            }
            const int lastPlace = static_cast<int>(playback.editor.song().order.size()) - 1;
            if (dice.oneIn(60))
                playback.jumpTo({dice.between(0, lastPlace), dice.between(0, stepCount - 1)});
            else if (dice.oneIn(60))
                playback.jumpToPlace(dice.between(0, lastPlace));
            playback.render(dice.between(1, stepFrames - 1));
        }
        columns += playback.columns;
        notesWithOldInstrument += playback.notesWithOldInstrument;
        notesEndedWithColumn += playback.notesEndedWithColumn;
    }
    CHECK(columns > 300);
    CHECK(notesWithOldInstrument > 500);
    CHECK(notesEndedWithColumn > 500);
}
