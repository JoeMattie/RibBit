// Instrument Track Lock Mode is switched in the middle of a column, together with edits, Undo and Redo. The three rules
// for it stand at Sequencer.

#include "core/edit/tests/TrackLockCases.h"
#include "core/playback/Sequencer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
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
std::string eventText(int track, const Note* note)
{
    const std::string where = "track " + std::to_string(track);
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

std::vector<std::string> textsOf(const std::vector<NoteEvent>& events)
{
    std::vector<std::string> texts;
    for (const NoteEvent& event : events)
        texts.push_back(eventText(event.track, noteOf(event)));
    return texts;
}

/// Plays the song of an editor and checks what must be right in every column, whatever somebody does:
/// - When a column ends in which the mode was switched, every track is let go.
/// - Each column begins with what the song has, and until the mode is switched it plays as on a sequencer that is new.
/// The song may play at most one step in a block.
class CheckedPlayback {
public:
    explicit CheckedPlayback(Song song, const PlayOptions& playOptions = {})
        : editor{std::move(song)}, options{playOptions}
    {
        sequencer.setOptions(options);
    }

    void play(const PlayPosition& from)
    {
        sequencer.play(from);
        jumps = true;
    }
    void jumpTo(const PlayPosition& to)
    {
        sequencer.jumpTo(to);
        jumps = true;
    }
    void jumpToPlace(int place)
    {
        sequencer.jumpToPlace(place);
        jumps = true;
    }

    /// The events of this block.
    const std::vector<NoteEvent>& render(int frames)
    {
        const Song& song = editor.song();
        const Sequencer before = sequencer;
        wasSwitched = wasSwitched || !(song.trackLockSwitch == followedSwitch);
        followedSwitch = song.trackLockSwitch;
        events.clear();
        sequencer.render(song, frames, events);
        if (!isPlaying())
            return events;
        if (beginsColumn(before))
            checkBeginning(song);
        else if (!wasSwitched)
            checkBlock(song, frames);
        return events;
    }

    bool isPlaying() const { return sequencer.state() == PlayState::playing; }
    int step() const { return sequencer.position().step; }
    std::optional<int> place() const { return sequencer.position().place; }

    Editor editor;
    // How often it met what the tests are about.
    int columns = 0;
    int columnsAfterSwitch = 0;

private:
    bool beginsColumn(const Sequencer& before)
    {
        if (sequencer.stepsStarted() == before.stepsStarted())
            return false;
        const bool goesOn =
            step() == before.position().step + 1 && sequencer.playingColumn() == before.playingColumn();
        const bool wasRefused = sequencer.takeRefusedJump();
        return (std::exchange(jumps, false) && !wasRefused) || !goesOn;
    }

    void checkBeginning(const Song& song)
    {
        ++columns;
        fresh = Sequencer(sampleRate);
        fresh.setOptions(options);
        fresh.play(sequencer.position(), RingingNotes::leaveAlone);
        std::vector<NoteEvent> expected;
        fresh.render(song, 1, expected);
        const auto behind = fresh.framesLeftInStep(song) - sequencer.framesLeftInStep(song);
        fresh.render(song, static_cast<int>(behind), expected); // Nothing, when it is 0.
        if (columns > 1 && std::exchange(wasSwitched, false)) {
            ++columnsAfterSwitch;
            REQUIRE(textsOf(events) == withEveryTrackLetGo(expected));
        } else {
            wasSwitched = false;
            REQUIRE(textsOf(events) == textsOf(expected));
        }
    }

    void checkBlock(const Song& song, int frames)
    {
        std::vector<NoteEvent> expected;
        fresh.render(song, frames, expected);
        REQUIRE(textsOf(events) == textsOf(expected));
        REQUIRE(sequencer.position() == fresh.position());
        REQUIRE(sequencer.framesLeftInStep(song) == fresh.framesLeftInStep(song));
    }

    static std::vector<std::string> withEveryTrackLetGo(const std::vector<NoteEvent>& notes)
    {
        std::vector<std::string> texts;
        for (int track = 0; track < trackCount; ++track) {
            texts.push_back(eventText(track, nullptr));
            for (const NoteEvent& event : notes)
                if (event.track == track && noteOf(event))
                    texts.push_back(eventText(track, noteOf(event)));
        }
        return texts;
    }

    static constexpr double sampleRate = 48000;
    PlayOptions options;
    Sequencer sequencer{sampleRate};
    Sequencer fresh{sampleRate};
    std::vector<NoteEvent> events;
    bool jumps = false;
    bool wasSwitched = false;
    std::optional<Identity> followedSwitch;
};

/// What the first column would play without the mode, but with the instruments that the mode gives it.
class ExpectedColumn {
public:
    explicit ExpectedColumn(Editor& editorToFollow) : editor{editorToFollow}
    {
        editor.onChange = [this] { withoutTrackLock.notice(editor.snapshot()); };
        editor.onChange();
    }

    void play(int place)
    {
        const Song& song = editor.song();
        isLocked = song.trackLock;
        heard = slotsOf(song, song.order.at(static_cast<std::size_t>(place)));
        sequencer.play({place, 0});
    }

    /// Nothing when the column has ended.
    std::optional<std::vector<std::string>> render(int frames)
    {
        std::vector<NoteEvent> events;
        const auto column = sequencer.playingColumn();
        const int stepBefore = sequencer.position().step;
        sequencer.render(withoutTrackLock.of(editor.song()), frames, events);
        if (column && (sequencer.playingColumn() != column || sequencer.position().step < stepBefore))
            return std::nullopt;
        for (NoteEvent& event : events)
            if (auto* start = std::get_if<NoteStart>(&event.action))
                start->note.instrument = instrumentOf(event.track, start->note);
        return textsOf(events);
    }

private:
    InstrumentNumber instrumentOf(int track, const Note& note) const
    {
        const auto* old = std::get_if<Note>(&heard.at({track, sequencer.position().step}));
        if (isLocked)
            return instrumentOfTrack(track);
        return old ? old->instrument : instrumentOn(editor.song(), track, note);
    }

    Editor& editor;
    WithoutTrackLock withoutTrackLock;
    Sequencer sequencer{48000};
    bool isLocked = false; ///< Whether the mode was on when the column began.
    SlotGrid heard;        ///< What the column began with.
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

/// Something that a person does near the step that plays.
Act anyAct(Dice& dice, const CheckedPlayback& playback)
{
    const Song& song = playback.editor.song();
    const int last = static_cast<int>(song.order.size()) - 1;
    const int playing = std::min(playback.place().value_or(0), last);
    const int place = dice.oneIn(4) ? dice.between(0, last) : playing;
    const int otherPlace = dice.between(0, last);
    const int track = dice.between(0, trackCount - 1);
    const int row = rowOf(track);
    const int otherRow = dice.between(0, rowCount - 1);
    const int step = std::min(playback.step() + dice.between(0, 7), stepCount - 1);
    const PatternId anyPattern =
        song.patterns[static_cast<std::size_t>(dice.between(0, static_cast<int>(song.patterns.size()) - 1))].id;

    switch (dice.between(0, 19)) {
    case 0:
    case 1:
    case 2: return song.trackLock ? switchTrackLockOff() : switchTrackLockOn({});
    case 3:
    case 4:
    case 5: return UndoOne{};
    case 6:
    case 7: return RedoOne{};
    case 8: return removeFromColumn({place, row});
    case 9:
    case 10: return setInOrder({place, row}, anyPattern);
    case 11:
        return last > 6 ? removeFromOrder(place)
                        : insertInOrder(place, song.order.at(static_cast<std::size_t>(otherPlace)));
    case 12: return dice.oneIn(2) ? moveInOrder(place, otherPlace) : removeFromOrder(place);
    case 13: return movePattern({place, row}, {otherPlace, otherRow});
    case 14: return dice.oneIn(2) ? addPatternIn({place, row}) : copyColumn(place);
    case 15: return copyPatternTo({otherPlace, otherRow}, {place, row}, CopyOfPattern::withNewNumber);
    case 16: return rotateSlots(place, SlotRect::wholeTrack(track), dice.between(-3, 3));
    case 17: return dice.oneIn(3) ? removePattern(anyPattern) : clearSlots(place, SlotRect::wholeTrack(track));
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

TEST_CASE("after a Track Lock switch the column plays on as without the mode, then every held note ends")
{
    for (const TrackLockCase& lockCase : trackLockCases()) {
        for (const bool inOneBlock : {true, false}) {
            CAPTURE(lockCase.name);
            CAPTURE(inOneBlock);
            CheckedPlayback playback{lockCase.song};
            ExpectedColumn column{playback.editor};
            for (const Act& act : lockCase.before)
                carryOut(act, playback.editor);
            playback.play({lockCase.place, 0});
            column.play(lockCase.place);
            bool hasEnded = false;
            playThrough(lockCase, playback.editor, inOneBlock, [&](int frames, int step) {
                CAPTURE(step);
                const auto heard = textsOf(playback.render(frames));
                const auto expected = hasEnded ? std::nullopt : column.render(frames);
                hasEnded = !expected;
                if (expected && isExact(lockCase, inOneBlock))
                    REQUIRE(heard == *expected);
            });
            CHECK(hasEnded);
        }
    }
}

TEST_CASE("with any edits, Undo, Redo, jumps and Track Lock switches, each next column plays what the song has")
{
    int columns = 0;
    int columnsAfterSwitch = 0;
    for (unsigned seed = 0; seed < 100; ++seed) {
        CAPTURE(seed);
        Dice dice{seed};
        const bool inOneBlock = dice.oneIn(2);
        CheckedPlayback playback{sessionSong(dice), {.loopPattern = dice.oneIn(4)}};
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
        columnsAfterSwitch += playback.columnsAfterSwitch;
    }
    CHECK(columns > 600);
    CHECK(columnsAfterSwitch > 400);
}
