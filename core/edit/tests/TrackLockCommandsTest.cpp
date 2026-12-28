// Instrument Track Lock Mode: switching it on and off, and what the notes hold in between.

#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "core/edit/tests/PatternText.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

/// One string for each column, with one character for each row: the number of its pattern, or a dot.
using Order = std::vector<std::string>;
using Instruments = std::vector<int>;

/// Patterns 0, 1 and so on. Each has one note on every track, which names instrument 20.
Song songWith(int patterns, const Order& order)
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (int number = 0; number < patterns; ++number) {
        Pattern& pattern = song.patterns.emplace_back();
        pattern.id = patternWithNumber(number);
        for (int track = 0; track < tracksInPattern; ++track)
            pattern.at({track, 2 * track}) = Note{.pitch = Pitch{40 + number % 80}, .instrument = InstrumentNumber{20}};
    }
    for (const std::string& rows : order) {
        Column& column = song.order.emplace_back();
        for (int row = 0; row < rowCount; ++row)
            if (const char number = rows.at(row); number != '.')
                column.at(row) = patternWithNumber(number - '0');
    }
    return song;
}

Order orderOf(const Song& song)
{
    Order order;
    for (const Column& column : song.order) {
        std::string& rows = order.emplace_back();
        for (const auto& pattern : column.patterns)
            rows += pattern ? std::to_string(shownNumber(*pattern)) : ".";
    }
    return order;
}

/// What the notes of a pattern hold, the first track first.
Instruments storedIn(const Song& song, int number)
{
    Instruments stored;
    for (const TrackSlots& slots : song.findPattern(patternWithNumber(number))->slots)
        for (const Slot& slot : slots)
            if (const auto* note = std::get_if<Note>(&slot))
                stored.push_back(note->instrument.value());
    return stored;
}

std::vector<SlotGrid> gridsOf(const Song& song)
{
    std::vector<SlotGrid> grids;
    for (const Column& column : song.order)
        grids.push_back(slotsOf(song, column));
    return grids;
}

bool isSame(const Song& one, const Song& other)
{
    return one == other && haveSameIdentities(one, other);
}

void switchOn(Editor& editor)
{
    REQUIRE(editor.apply(switchTrackLockOn({})).ok());
    REQUIRE(editor.song().trackLock);
}

} // namespace

TEST_CASE("switching Track Lock on gives every track an instrument")
{
    Song song = songWithFourPatterns();
    song.instruments.at(0).name = "Bass";
    const Instrument starting{.name = "Any", .synthVersion = SynthVersion{3}, .controls = {{"tune", 7.0}}};
    std::vector<Instrument> expected = song.instruments;
    SUBCASE("a song with one")
    {
        for (int number = 2; number <= trackCount; ++number)
            expected.emplace_back(starting).name = "Instrument " + std::to_string(number);
    }
    SUBCASE("a song with more than enough keeps them all")
    {
        song.instruments.resize(20, {.name = "Own", .controls = {}});
        for (Instrument& instrument : song.instruments)
            instrument.sound = Identity();
        expected = song.instruments;
    }
    Editor editor{song};
    REQUIRE(editor.apply(switchTrackLockOn(starting)).ok());
    CHECK(editor.song().instruments == expected);
}

TEST_CASE("Track Lock needs its sixteen instruments")
{
    Editor editor{songWith(1, {"0..."})};
    switchOn(editor);
    CHECK_FALSE(editor.apply(removeInstrument(InstrumentNumber{16})).ok());
    REQUIRE(editor.apply(addInstrument({.name = "Seventeen", .controls = {}})).ok());
    CHECK(editor.apply(removeInstrument(InstrumentNumber{17})).ok());
}

TEST_CASE("with Track Lock on, no command gives a note another instrument")
{
    Editor editor{songWith(1, {"0.0."})};
    switchOn(editor);
    const auto before = editor.snapshot();
    REQUIRE(editor.apply(setInstrumentOfNotes(0, SlotRect::wholeGrid(), InstrumentNumber{7})).ok());
    CHECK(editor.snapshot() == before); // So there is no Undo step either.

    REQUIRE(editor.apply(setSlot(0, {9, 30}, Note{.instrument = InstrumentNumber{7}})).ok());
    CHECK(std::get<Note>(gridsOf(editor.song()).at(0).at({9, 30})).instrument == InstrumentNumber{10});
    CHECK(std::get<Note>(gridsOf(editor.song()).at(0).at({1, 30})).instrument == InstrumentNumber{2});
}

TEST_CASE("with Track Lock on, transpose goes by the drums of the tracks")
{
    Editor editor{songWith(1, {"0.0."})};
    switchOn(editor);
    REQUIRE(editor.apply(setInstrumentDrum(InstrumentNumber{9}, true)).ok()); // The first track of the third row.
    REQUIRE(editor.apply(transposeSlots(0, {.track = 8, .tracks = 4, .steps = stepCount}, 5)).ok());
    const Pattern& pattern = editor.song().patterns.at(0);
    CHECK(std::get<Note>(pattern.at({0, 0})).pitch == Pitch{40});
    CHECK(std::get<Note>(pattern.at({1, 2})).pitch == Pitch{45});
}

TEST_CASE("switching Track Lock off gives each further row a copy, and every slot stays as it was")
{
    struct Case {
        int patterns;
        Order before;
        Order after;
    };
    const std::vector<Case> cases{
        {1, {"0..."}, {"0..."}},
        {1, {"..0."}, {"..0."}},
        {1, {"0.0."}, {"0.1."}},                                 // Twice in one column.
        {1, {"0...", ".0..", "...0"}, {"0...", ".1..", "...2"}}, // In three rows.
        {1, {"0000"}, {"0123"}},
        {1, {"..0.", "..0.", "0...", "0..."}, {"..1.", "..1.", "0...", "0..."}}, // Repeats stay repeats.
        {2, {"01..", "10.."}, {"02..", "13.."}},
        {3, {"0.0."}, {"0.3."}}, // 1 and 2 have notes, although they do not play.
    };
    for (const Case& one : cases) {
        CAPTURE(one.before);
        Editor editor{songWith(one.patterns, one.before)};
        switchOn(editor);
        const Song locked = editor.song();
        REQUIRE(editor.apply(switchTrackLockOff()).ok());
        const Song unlocked = editor.song();
        CHECK_FALSE(unlocked.trackLock);
        CHECK(orderOf(unlocked) == one.after);
        CHECK(gridsOf(unlocked) == gridsOf(locked));

        REQUIRE(editor.undo());
        CHECK(isSame(editor.song(), locked));
        REQUIRE(editor.redo());
        CHECK(isSame(editor.song(), unlocked));
    }
}

TEST_CASE("the notes that Track Lock would change are counted once, also when their pattern stands in several rows")
{
    CHECK(notesThatTrackLockChanges(makeNewSong()) == 0);
    Song song = songWith(3, {"01..", "1.0."}); // Pattern 2 stands nowhere, so no track decides about it.
    CHECK(notesThatTrackLockChanges(song) == 8);
    song.patterns[0].at({0, 0}) = Note{.instrument = InstrumentNumber{1}}; // Right in the top row, but not in the third.
    CHECK(notesThatTrackLockChanges(song) == 8);
    song.order.pop_back();
    CHECK(notesThatTrackLockChanges(song) == 7);
    Editor editor{song};
    switchOn(editor);
    CHECK(notesThatTrackLockChanges(editor.song()) == 0);
}

TEST_CASE("switching Track Lock off is refused when the song would have too many patterns")
{
    Editor editor{songWith(mostPatterns, {"0.0."})};
    switchOn(editor);
    const auto before = editor.snapshot();
    CHECK(editor.apply(switchTrackLockOff()).error().message == "A song can have 1000 patterns at most.");
    CHECK(editor.snapshot() == before);

    REQUIRE(editor.apply(removeFromColumn({0, 2})).ok());
    CHECK(editor.apply(switchTrackLockOff()).ok()); // Now nothing has to be copied.
}

TEST_CASE("Undo of switching Track Lock on brings back every instrument, also after Save")
{
    const Song first = songWith(3, {"0.0.", "1..."});
    Editor editor{first};
    switchOn(editor);
    editor.markSaved();
    REQUIRE(editor.undo());
    CHECK(isSame(editor.song(), first));
    CHECK(editor.hasUnsavedChanges());
    REQUIRE(editor.redo());
    CHECK_FALSE(editor.hasUnsavedChanges());

    REQUIRE(editor.apply(switchTrackLockOff()).ok());
    CHECK(editor.hasUnsavedChanges());
    REQUIRE(editor.undo());
    REQUIRE(editor.undo());
    CHECK(isSame(editor.song(), first));
}

TEST_CASE("a pattern that stands nowhere while Track Lock is on keeps its instruments")
{
    Editor editor{songWith(3, {"0...", "..1."})};
    switchOn(editor);
    REQUIRE(editor.apply(removeFromColumn({1, 2})).ok()); // Pattern 1 goes while the lock is on.
    REQUIRE(editor.apply(switchTrackLockOff()).ok());
    CHECK(storedIn(editor.song(), 0) == Instruments{1, 2, 3, 4});
    CHECK(storedIn(editor.song(), 1) == Instruments{9, 10, 11, 12});
    CHECK(storedIn(editor.song(), 2) == Instruments{20, 20, 20, 20});
}

TEST_CASE("automation notes are in every copy that switching Track Lock off makes, and Undo takes the copies away")
{
    Song song = songWith(2, {"0.01"});
    const Automation back{{{1, 3}, {.changes = {{"own_instrument.2.cutoff", 500.0}, {"track.9.mute", "on"}}, .glide = true}},
                          {{3, 31}, {.changes = {{"master.volume", 40.0}}}}};
    song.patterns[0].automation = back;
    Editor editor{std::move(song)};
    switchOn(editor);
    const Song locked = editor.song();
    CHECK(locked.patterns[0].automation == back);

    REQUIRE(editor.apply(switchTrackLockOff()).ok());
    CHECK(orderOf(editor.song()) == Order{"0.21"});
    CHECK(editor.song().findPattern(patternWithNumber(0))->automation == back);
    CHECK(editor.song().findPattern(patternWithNumber(2))->automation == back);
    CHECK(editor.song().findPattern(patternWithNumber(1))->automation.empty());
    REQUIRE(editor.undo());
    CHECK(editor.song() == locked);
}

TEST_CASE("switching Track Lock to what it is already changes nothing")
{
    Editor editor{songWith(1, {"0.0."})};
    REQUIRE(editor.apply(switchTrackLockOff()).ok());
    CHECK_FALSE(editor.canUndo());
    CHECK(orderOf(editor.song()) == Order{"0.0."});

    switchOn(editor);
    const auto before = editor.snapshot();
    REQUIRE(editor.apply(switchTrackLockOn({})).ok());
    CHECK(editor.snapshot() == before);
}
