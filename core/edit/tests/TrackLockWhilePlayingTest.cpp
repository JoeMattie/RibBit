// Switching Instrument Track Lock Mode while a column plays.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "core/playback/Sequencer.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <map>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

/// Which instrument each track plays. Both count as on screen, from 1.
using Heard = std::map<int, int>;

constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second.

std::vector<int> valuesOn(const std::vector<NoteEvent>& events, int track, bool instruments)
{
    std::vector<int> values;
    for (const NoteEvent& event : events)
        if (event.track == track)
            if (const auto* start = std::get_if<NoteStart>(&event.action))
                values.push_back(instruments ? start->note.instrument.value() : start->note.pitch.value());
    return values;
}

std::vector<int> stepsStartedOn(const std::vector<NoteEvent>& events, int track)
{
    std::vector<int> steps;
    for (const NoteEvent& event : events)
        if (event.track == track)
            if (const auto* start = std::get_if<NoteStart>(&event.action))
                steps.push_back(start->step);
    return steps;
}

/// Middle C on this many steps, but another pitch on one of them, counted from 0.
std::vector<int> middleCsWith(int pitch, int index, int steps)
{
    std::vector<int> pitches(static_cast<std::size_t>(steps), 60);
    pitches.at(static_cast<std::size_t>(index)) = pitch;
    return pitches;
}

/// Pattern 0 stands in the first and in the third row, and pattern 1 stands nowhere. Each has the same note on every step
/// of its first track. Track Lock is on, and the first four steps are over.
struct SharedPatternPlays {
    SharedPatternPlays()
    {
        change(switchTrackLockOn({}));
        sequencer.play({0, 0});
        REQUIRE(hearSteps(4) == Heard{{1, 1}, {9, 9}});
    }

    static Song song()
    {
        Song song = songOf({.id = patternWithNumber(0)});
        song.patterns.push_back({.id = patternWithNumber(1)});
        for (Pattern& pattern : song.patterns)
            pattern.slots.at(0).fill(Note{.pitch = Pitch{60 + shownNumber(pattern.id)}});
        song.order.at(0).at(2) = patternWithNumber(0);
        return song;
    }

    void change(const Command& command) { REQUIRE(editor.apply(command).ok()); }

    /// Every track may play only one instrument during these steps.
    Heard hearSteps(int steps)
    {
        events.clear();
        sequencer.render(editor.song(), steps * stepFrames, events);
        Heard heard;
        for (const NoteEvent& event : events)
            if (const auto* start = std::get_if<NoteStart>(&event.action))
                CHECK(heard.emplace(event.track + 1, start->note.instrument.value()).first->second
                    == start->note.instrument.value());
        return heard;
    }

    Editor editor{song()};
    Sequencer sequencer{48000};
    std::vector<NoteEvent> events;
};

/// Pattern 0 stands in the first and the third row, and pattern 1 stands nowhere. Both hold middle C on every step of
/// their first track, so the two patterns hold the same notes. Track Lock is on, and the first four steps are over.
struct SameNotesPatternPlays {
    explicit SameNotesPatternPlays(bool loops = false)
    {
        change(switchTrackLockOn({}));
        sequencer.setOptions({.loopPattern = loops});
        sequencer.play({0, 0});
        render(4);
        REQUIRE(pitchesOn(0) == std::vector<int>(4, 60));
        REQUIRE(pitchesOn(8) == std::vector<int>(4, 60));
    }

    static Song song()
    {
        Song song = songOf({.id = patternWithNumber(0)});
        song.patterns.push_back({.id = patternWithNumber(1)});
        for (Pattern& pattern : song.patterns)
            pattern.slots.at(0).fill(Note{.pitch = Pitch{60}});
        song.order.at(0).at(2) = patternWithNumber(0);
        return song;
    }

    void change(const Command& command) { REQUIRE(editor.apply(command).ok()); }

    void render(int steps)
    {
        events.clear();
        sequencer.render(editor.song(), steps * stepFrames, events);
    }

    std::vector<int> pitchesOn(int track) const { return valuesOn(events, track, false); }
    std::vector<int> instrumentsOn(int track) const { return valuesOn(events, track, true); }

    void changePitch(int track, int step, int pitch)
    {
        change(setPitches(0, {{SlotPosition{track, step}, Pitch{pitch}}}));
    }

    Editor editor{song()};
    Sequencer sequencer{48000};
    std::vector<NoteEvent> events;
};

} // namespace

TEST_CASE("after Track Lock goes off, another instrument waits for the next column, and only its own row hears it")
{
    SharedPatternPlays session;
    session.change(switchTrackLockOff());
    session.hearSteps(1);
    SUBCASE("in the row that got the copy")
    {
        session.change(setInstrumentOfNotes(0, SlotRect::wholeTrack(8), InstrumentNumber{5}));
        CHECK(session.hearSteps(stepCount - 5) == Heard{{1, 1}, {9, 9}});
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 5}});
    }
    SUBCASE("in the row that kept the pattern")
    {
        session.change(setInstrumentOfNotes(0, SlotRect::wholeTrack(0), InstrumentNumber{5}));
        CHECK(session.hearSteps(stepCount - 5) == Heard{{1, 1}, {9, 9}});
        CHECK(session.hearSteps(1) == Heard{{1, 5}, {9, 9}});
    }
}

TEST_CASE("a row whose pattern was changed in the song plays its old one to the end when Track Lock goes off")
{
    SharedPatternPlays session;
    SUBCASE("another pattern")
    {
        session.change(setInOrder({0, 2}, patternWithNumber(1)));
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 9}});
        session.change(switchTrackLockOff());
        CHECK(session.hearSteps(stepCount - 5) == Heard{{1, 1}, {9, 9}});
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 9}});
        CHECK(valuesOn(session.events, 8, false) == std::vector{61}); // Pattern 1.
        session.change(setInstrumentOfNotes(0, SlotRect::wholeTrack(8), InstrumentNumber{5}));
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 5}});
    }
    SUBCASE("moved to a row that was empty")
    {
        session.change(movePattern({0, 2}, {0, 1}));
        session.change(movePattern({0, 0}, {0, 3}));
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 9}});
        session.change(switchTrackLockOff());
        const Heard rest = session.hearSteps(stepCount - 5); // The new rows may join in before the column ends.
        CHECK(rest.at(1) == 1);
        CHECK(rest.at(9) == 9);
        CHECK(session.hearSteps(1) == Heard{{5, 5}, {13, 13}});
    }
}

TEST_CASE("a separate pattern with the same notes does not take over when Track Lock goes off")
{
    SameNotesPatternPlays session;
    session.change(setInOrder({0, 2}, patternWithNumber(1)));
    session.render(1);
    CHECK(session.pitchesOn(8) == std::vector{60});

    session.change(switchTrackLockOff());
    session.render(1);
    CHECK(session.pitchesOn(8) == std::vector{60});
    session.changePitch(8, 8, 72);
    session.render(stepCount - 6);
    CHECK(session.pitchesOn(8) == std::vector<int>(stepCount - 6, 60));

    // After the column ends, the replacement plays, with the instrument of its track.
    session.render(9);
    CHECK(session.pitchesOn(8).back() == 72);
    CHECK(session.instrumentsOn(8) == std::vector<int>(9, 9));
}

TEST_CASE("a replacement and a Track Lock switch in one block: the next column plays the replacement")
{
    SameNotesPatternPlays session;
    session.change(setInOrder({0, 2}, patternWithNumber(1)));
    session.change(switchTrackLockOff());
    session.render(1);
    session.changePitch(8, 8, 72);
    session.render(stepCount - 5);
    session.render(stepCount);
    CHECK(session.pitchesOn(8) == middleCsWith(72, 8, stepCount));
    CHECK(session.pitchesOn(0) == std::vector<int>(stepCount, 60));
}

TEST_CASE("when Track Lock goes off, a row that gets a copy hears edits of it at once, also after Undo and Redo")
{
    SUBCASE("an edit of the copy")
    {
        SameNotesPatternPlays session;
        session.change(switchTrackLockOff());
        session.render(1);
        session.changePitch(8, 8, 72);
        session.render(stepCount - 5);
        CHECK(session.pitchesOn(8) == middleCsWith(72, 3, stepCount - 5));
        CHECK(session.pitchesOn(0) == std::vector<int>(stepCount - 5, 60));
        session.render(9);
        CHECK(session.pitchesOn(8).back() == 72);
        CHECK(session.pitchesOn(0) == std::vector<int>(9, 60));
    }
    SUBCASE("after Undo of the switch, both rows hear an edit of the shared pattern")
    {
        SameNotesPatternPlays session;
        session.change(switchTrackLockOff());
        session.render(1);
        REQUIRE(session.editor.undo());
        session.changePitch(0, 8, 75);
        session.render(4);
        CHECK(session.pitchesOn(8) == (std::vector{60, 60, 60, 75}));
        CHECK(session.pitchesOn(0) == (std::vector{60, 60, 60, 75}));
    }
    SUBCASE("after Redo of the switch, an edit of the copy")
    {
        SameNotesPatternPlays session;
        session.change(switchTrackLockOff());
        session.render(1);
        REQUIRE(session.editor.undo());
        REQUIRE(session.editor.redo());
        session.changePitch(8, 8, 72);
        session.render(stepCount - 5);
        CHECK(session.pitchesOn(8) == middleCsWith(72, 3, stepCount - 5));
        CHECK(session.pitchesOn(0) == std::vector<int>(stepCount - 5, 60));
        session.render(9);
        CHECK(session.pitchesOn(8).back() == 72);
        CHECK(session.pitchesOn(0) == std::vector<int>(9, 60));
    }
}

TEST_CASE("a row whose copy somebody took out of the song plays it as last heard, also when Track Lock goes on again")
{
    SameNotesPatternPlays session;
    session.change(switchTrackLockOff());
    session.render(1);
    SUBCASE("emptied, and a new pattern gets its number")
    {
        session.change(clearSlots(0, SlotRect::wholeTrack(8)));
        session.change(removeFromColumn({0, 2}));
        session.render(1);
        session.change(addPatternIn({0, 1}));
        session.render(1);
        session.change(switchTrackLockOn({}));
        session.render(stepCount - 7);
        CHECK(session.pitchesOn(8).empty());
        CHECK(session.pitchesOn(0) == std::vector<int>(stepCount - 7, 60));
    }
    SUBCASE("emptied, and a new pattern in its place gets its number")
    {
        session.change(clearSlots(0, SlotRect::wholeTrack(8)));
        session.change(removeFromColumn({0, 2}));
        session.render(1);
        session.change(addPatternIn({0, 2}));
        session.change(setSlot(0, {8, 12}, Note{.pitch = Pitch{72}}));
        session.render(1);
        session.change(switchTrackLockOn({}));
        session.render(stepCount - 7);
        CHECK(session.pitchesOn(8).empty());
        session.render(stepCount);
        CHECK(session.pitchesOn(8) == std::vector{72});
    }
    SUBCASE("the same in one block, with an edit of the pattern above")
    {
        session.change(clearSlots(0, SlotRect::wholeTrack(8)));
        session.change(removeFromColumn({0, 2}));
        session.change(addPatternIn({0, 1}));
        session.change(switchTrackLockOn({}));
        session.changePitch(0, 9, 72);
        session.render(stepCount - 5);
        CHECK(session.pitchesOn(8) == std::vector<int>(stepCount - 5, 60));
        CHECK(session.pitchesOn(0) == middleCsWith(72, 4, stepCount - 5));
    }
    SUBCASE("deleted")
    {
        session.changePitch(8, 8, 72);
        session.render(1);
        session.change(removePattern(patternWithNumber(2)));
        session.render(1);
        session.change(switchTrackLockOn({}));
        session.render(stepCount - 7);
        CHECK(session.pitchesOn(8) == middleCsWith(72, 1, stepCount - 7));
        CHECK(session.pitchesOn(0) == std::vector<int>(stepCount - 7, 60));
    }
}

TEST_CASE("when Track Lock goes off, two rows sharing a pattern and a third row on another of the same notes each hear their own edits")
{
    const auto makeSong = [] {
        Song song = SameNotesPatternPlays::song();
        song.order.at(0).at(1) = patternWithNumber(1);
        return song;
    };
    SUBCASE("edits of the copy and of the other pattern are heard at once, each in its own row")
    {
        Editor editor{makeSong()};
        Sequencer sequencer{48000};
        std::vector<NoteEvent> events;
        auto render = [&](int steps) {
            events.clear();
            sequencer.render(editor.song(), steps * stepFrames, events);
        };
        REQUIRE(editor.apply(switchTrackLockOn({})).ok());
        sequencer.play({0, 0});
        render(4);
        REQUIRE(editor.apply(switchTrackLockOff()).ok());
        render(1);
        REQUIRE(editor.apply(setPitches(0, {{SlotPosition{4, 8}, Pitch{65}}, {SlotPosition{8, 8}, Pitch{72}}})).ok());
        render(stepCount - 5);
        CHECK(valuesOn(events, 0, false) == std::vector<int>(stepCount - 5, 60));
        CHECK(valuesOn(events, 4, false) == middleCsWith(65, 3, stepCount - 5));
        CHECK(valuesOn(events, 8, false) == middleCsWith(72, 3, stepCount - 5));
        render(9);
        CHECK(valuesOn(events, 0, false) == std::vector<int>(9, 60));
        CHECK(valuesOn(events, 4, false).back() == 65);
        CHECK(valuesOn(events, 8, false).back() == 72);
    }
    SUBCASE("a row replaced by the third row's pattern keeps its old pattern to the end")
    {
        Editor editor{makeSong()};
        Sequencer sequencer{48000};
        std::vector<NoteEvent> events;
        auto render = [&](int steps) {
            events.clear();
            sequencer.render(editor.song(), steps * stepFrames, events);
        };
        REQUIRE(editor.apply(switchTrackLockOn({})).ok());
        sequencer.play({0, 0});
        render(4);
        REQUIRE(editor.apply(setInOrder({0, 2}, patternWithNumber(1))).ok());
        render(1);
        REQUIRE(editor.apply(switchTrackLockOff()).ok());
        REQUIRE(editor.apply(setPitches(0, {{SlotPosition{4, 8}, Pitch{65}}, {SlotPosition{8, 8}, Pitch{72}}})).ok());
        render(stepCount - 5);
        CHECK(valuesOn(events, 0, false) == std::vector<int>(stepCount - 5, 60));
        CHECK(valuesOn(events, 4, false) == middleCsWith(65, 3, stepCount - 5));
        CHECK(valuesOn(events, 8, false) == std::vector<int>(stepCount - 5, 60));
        render(9);
        CHECK(valuesOn(events, 0, false) == std::vector<int>(9, 60));
        CHECK(valuesOn(events, 4, false).back() == 65);
        CHECK(valuesOn(events, 8, false).back() == 72);
        CHECK(valuesOn(events, 8, true) == std::vector<int>(9, 9));
    }
}

TEST_CASE("an edit is heard at once when Track Lock switches in the same block, once or twice")
{
    SUBCASE("an edit and off in one block")
    {
        SameNotesPatternPlays session;
        session.changePitch(0, 8, 72);
        session.change(switchTrackLockOff());
        session.render(stepCount - 4);
        CHECK(session.pitchesOn(0) == middleCsWith(72, 4, stepCount - 4));
        CHECK(session.pitchesOn(8) == middleCsWith(72, 4, stepCount - 4));
        session.render(9);
        CHECK(session.pitchesOn(0).back() == 72);
        CHECK(session.pitchesOn(8).back() == 72);
        CHECK(session.instrumentsOn(0) == std::vector<int>(9, 1));
        CHECK(session.instrumentsOn(8) == std::vector<int>(9, 9));
    }
    SUBCASE("an edit, off and on again in one block")
    {
        SameNotesPatternPlays session;
        session.changePitch(0, 8, 72);
        session.change(switchTrackLockOff());
        session.change(switchTrackLockOn({}));
        session.render(stepCount - 4);
        CHECK(session.pitchesOn(0) == middleCsWith(72, 4, stepCount - 4));
        CHECK(session.pitchesOn(8) == middleCsWith(72, 4, stepCount - 4));
        session.render(9);
        CHECK(session.pitchesOn(0).back() == 72);
        CHECK(session.pitchesOn(8).back() == 72);
        CHECK(session.instrumentsOn(0) == std::vector<int>(9, 1));
        CHECK(session.instrumentsOn(8) == std::vector<int>(9, 9));
    }
}

TEST_CASE("an empty pattern moved in the column plays a new note in its old row until the column ends, also when Track Lock goes off")
{
    Song song = songWithFourPatterns();
    song.order.at(0).at(1).reset();
    song.order.at(0).at(3).reset();
    Editor editor{song};
    Sequencer sequencer{48000};
    std::vector<NoteEvent> events;
    auto render = [&](int steps) {
        events.clear();
        sequencer.render(editor.song(), steps * stepFrames, events);
    };
    REQUIRE(editor.apply(switchTrackLockOn({})).ok());
    sequencer.play({0, 0});
    render(4);
    REQUIRE(editor.apply(movePattern({0, 2}, {0, 1})).ok());
    REQUIRE(editor.apply(switchTrackLockOff()).ok());
    render(1);
    REQUIRE(editor.apply(setSlot(0, {4, 31}, Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}})).ok());
    render(stepCount - 5);
    CHECK(stepsStartedOn(events, 4).empty());
    CHECK(stepsStartedOn(events, 8) == std::vector{31});
    CHECK(valuesOn(events, 8, true) == std::vector{9});
    render(stepCount);
    CHECK(stepsStartedOn(events, 4) == std::vector{31});
    CHECK(stepsStartedOn(events, 8).empty());
    CHECK(valuesOn(events, 4, true) == std::vector{1});
}

TEST_CASE("under Track Lock a song with one instrument keeps every track sounding after the mode goes on and Undo takes it back")
{
    Song song = songWithFourPatterns();
    for (int number = 0; number < rowCount; ++number) {
        Pattern& pattern = song.patterns.at(static_cast<std::size_t>(number));
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = 0; step < stepCount; ++step)
                pattern.at({track, step}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}};
    }
    song.patterns.push_back({.id = patternWithNumber(rowCount)});
    song.order.push_back(Column::with(patternWithNumber(rowCount)));
    Editor editor{song};
    Sequencer sequencer{48000};
    std::vector<NoteEvent> events;
    auto render = [&](int steps) {
        events.clear();
        sequencer.render(editor.song(), steps * stepFrames, events);
    };
    sequencer.play({0, 0});
    render(1);
    REQUIRE(editor.apply(removeFromOrder(0)).ok());
    REQUIRE(editor.apply(switchTrackLockOn({})).ok());
    render(1);
    for (int track = 0; track < trackCount; ++track)
        CHECK(valuesOn(events, track, true) == std::vector{1});
    REQUIRE(editor.undo());
    render(1);
    for (int track = 0; track < trackCount; ++track)
        CHECK(valuesOn(events, track, true) == std::vector{1});
}

TEST_CASE("switching Track Lock on in a column keeps one pattern's instrument 5 in both rows to the end")
{
    Song song = songOf({.id = patternWithNumber(0)});
    Pattern& pattern = song.patterns.at(0);
    for (int step = 0; step < stepCount; ++step)
        pattern.at({0, step}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{5}};
    song.order.at(0).at(2) = patternWithNumber(0);
    Editor editor{song};
    Sequencer sequencer{48000};
    std::vector<NoteEvent> events;
    auto render = [&](int steps) {
        events.clear();
        sequencer.render(editor.song(), steps * stepFrames, events);
    };
    sequencer.play({0, 0});
    render(4);
    REQUIRE(editor.apply(switchTrackLockOn({})).ok());
    render(stepCount - 4);
    CHECK(valuesOn(events, 0, true) == std::vector<int>(stepCount - 4, 5));
    CHECK(valuesOn(events, 8, true) == std::vector<int>(stepCount - 4, 5));
    render(1);
    CHECK(valuesOn(events, 0, true) == std::vector{1});
    CHECK(valuesOn(events, 8, true) == std::vector{9});
}

TEST_CASE("after Track Lock off, Undo and off again in one block, a row hears edits of its copy at once")
{
    SameNotesPatternPlays session;
    session.change(switchTrackLockOff());
    REQUIRE(session.editor.undo());
    session.change(switchTrackLockOff());
    session.render(1);
    session.changePitch(8, 8, 72);
    session.render(stepCount - 5);
    CHECK(session.pitchesOn(8) == middleCsWith(72, 3, stepCount - 5));
    CHECK(session.pitchesOn(0) == std::vector<int>(stepCount - 5, 60));
    session.render(9);
    CHECK(session.pitchesOn(8).back() == 72);
}

TEST_CASE("with Loop on one column, a Track Lock switch counts again on the next round")
{
    SameNotesPatternPlays session{true};
    session.change(switchTrackLockOff());
    session.render(1);
    session.changePitch(8, 8, 72);
    session.render(stepCount - 5);
    CHECK(session.pitchesOn(8) == middleCsWith(72, 3, stepCount - 5));
    CHECK(session.pitchesOn(0) == std::vector<int>(stepCount - 5, 60));
    session.render(9);
    CHECK(session.pitchesOn(8).back() == 72);
    CHECK(session.pitchesOn(0) == std::vector<int>(9, 60));
}

TEST_CASE("after a Track Lock switch, a note plays the old instrument of its slot, or else goes by the mode the column began with")
{
    // On every other step a note with instrument 5. The new ones come in between, with instrument 7.
    Song song = songOf({.id = patternWithNumber(0)});
    for (int step = 0; step < stepCount; step += 2)
        song.patterns.at(0).at({1, step}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{5}};
    while (song.instruments.size() < trackCount)
        song.instruments.push_back({.name = "Sound"});
    Editor editor{song};
    Sequencer sequencer{48000};
    const auto playedIn = [&](int steps) {
        std::vector<NoteEvent> events;
        sequencer.render(editor.song(), steps * stepFrames, events);
        return valuesOn(events, 1, true);
    };
    const auto change = [&](const Command& command) { REQUIRE(editor.apply(command).ok()); };
    const Command newNote = setSlot(0, {1, 5}, Note{.pitch = Pitch{65}, .instrument = InstrumentNumber{7}});
    SUBCASE("it began without the mode, which goes on: a new note is written with the instrument of its track")
    {
        sequencer.play({0, 0});
        REQUIRE(playedIn(4) == std::vector{5, 5});
        change(switchTrackLockOn({}));
        change(newNote);
        CHECK(playedIn(4) == std::vector{5, 2, 5});
    }
    SUBCASE("it began without the mode, which goes on and off again: a new note keeps its own instrument")
    {
        sequencer.play({0, 0});
        REQUIRE(playedIn(4) == std::vector{5, 5});
        change(switchTrackLockOn({}));
        change(switchTrackLockOff());
        change(newNote);
        CHECK(playedIn(4) == std::vector{5, 7, 5});
        REQUIRE(playedIn(stepCount - 8).size() == (stepCount - 8) / 2);
        CHECK(playedIn(8) == std::vector{2, 2, 2, 7, 2}); // The switch gave the old notes the instrument of the track.
    }
    SUBCASE("it began with the mode, which goes off: every note plays the instrument of its track")
    {
        change(switchTrackLockOn({}));
        sequencer.play({0, 0});
        REQUIRE(playedIn(4) == std::vector{2, 2});
        change(switchTrackLockOff());
        change(newNote);
        CHECK(playedIn(4) == std::vector{2, 2, 2});
        REQUIRE(playedIn(stepCount - 8).size() == (stepCount - 8) / 2);
        CHECK(playedIn(8) == std::vector{2, 2, 2, 7, 2});
    }
    SUBCASE("a slot that is empty for a while keeps its old instrument")
    {
        sequencer.play({0, 0});
        REQUIRE(playedIn(4) == std::vector{5, 5});
        change(switchTrackLockOn({}));
        change(clearSlots(0, SlotRect::single({1, 6})));
        CHECK(playedIn(1) == std::vector{5});
        SUBCASE("until Undo")
        {
            REQUIRE(editor.undo());
        }
        SUBCASE("until somebody writes another note")
        {
            change(setSlot(0, {1, 6}, Note{.pitch = Pitch{65}, .instrument = InstrumentNumber{7}}));
        }
        CHECK(playedIn(3) == std::vector{5});
    }
}
