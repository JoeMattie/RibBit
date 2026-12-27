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

TEST_CASE("after Track Lock goes off, an edit waits for the next column, and only its own row hears it")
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
        CHECK(std::get<NoteStart>(session.events.back().action).note.pitch == Pitch{61}); // Pattern 1.
        session.change(setInstrumentOfNotes(0, SlotRect::wholeTrack(8), InstrumentNumber{5}));
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 5}});
    }
    SUBCASE("moved to a row that was empty")
    {
        session.change(movePattern({0, 2}, {0, 1}));
        session.change(movePattern({0, 0}, {0, 3}));
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 9}});
        session.change(switchTrackLockOff());
        CHECK(session.hearSteps(stepCount - 5) == Heard{{1, 1}, {9, 9}});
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

TEST_CASE("the replacement and the switch are handled the same in one block and in two under Track Lock")
{
    for (const bool inOneBlock : {true, false}) {
        CAPTURE(inOneBlock);
        SameNotesPatternPlays session;
        session.change(setInOrder({0, 2}, patternWithNumber(1)));
        if (!inOneBlock) {
            session.render(1);
            CHECK(session.pitchesOn(8) == std::vector{60});
        }
        session.change(switchTrackLockOff());
        session.render(1);
        CHECK(session.pitchesOn(8) == std::vector{60});
        session.changePitch(8, 8, 72);
        const int stepsLeft = inOneBlock ? stepCount - 5 : stepCount - 6;
        session.render(stepsLeft);
        CHECK(session.pitchesOn(8) == std::vector<int>(stepsLeft, 60));
        session.render(9);
        CHECK(session.pitchesOn(8).back() == 72);
    }
}

TEST_CASE("the real copy of Track Lock off is heard from the next column, and Undo brings it back while Redo waits")
{
    SUBCASE("the copy's edit is heard from the next column only")
    {
        SameNotesPatternPlays session;
        session.change(switchTrackLockOff());
        session.render(1);
        session.changePitch(8, 8, 72);
        session.render(stepCount - 5);
        CHECK(session.pitchesOn(8) == std::vector<int>(stepCount - 5, 60));
        session.render(9);
        CHECK(session.pitchesOn(8).back() == 72);
        CHECK(session.pitchesOn(0) == std::vector<int>(9, 60));
    }
    SUBCASE("Undo of the switch brings the shared pattern back")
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
    SUBCASE("Redo of the switch waits for the next column")
    {
        SameNotesPatternPlays session;
        session.change(switchTrackLockOff());
        session.render(1);
        REQUIRE(session.editor.undo());
        REQUIRE(session.editor.redo());
        session.changePitch(8, 8, 72);
        session.render(stepCount - 5);
        CHECK(session.pitchesOn(8) == std::vector<int>(stepCount - 5, 60));
        session.render(9);
        CHECK(session.pitchesOn(8).back() == 72);
        CHECK(session.pitchesOn(0) == std::vector<int>(9, 60));
    }
}

TEST_CASE("under Track Lock, two rows sharing a pattern and a third row on another of the same notes go over from the next column")
{
    const auto makeSong = [] {
        Song song = SameNotesPatternPlays::song();
        song.order.at(0).at(1) = patternWithNumber(1);
        return song;
    };
    SUBCASE("copies and edits are heard from the next column, each in its own row")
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
        for (const int track : {0, 4, 8})
            CHECK(valuesOn(events, track, false) == std::vector<int>(stepCount - 5, 60));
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
        REQUIRE(editor.apply(switchTrackLockOff()).ok());
        render(1);
        REQUIRE(editor.apply(setPitches(0, {{SlotPosition{4, 8}, Pitch{65}}, {SlotPosition{8, 8}, Pitch{72}}})).ok());
        render(stepCount - 5);
        for (const int track : {0, 4, 8})
            CHECK(valuesOn(events, track, false) == std::vector<int>(stepCount - 5, 60));
        render(9);
        CHECK(valuesOn(events, 0, false) == std::vector<int>(9, 60));
        CHECK(valuesOn(events, 4, false).back() == 65);
        CHECK(valuesOn(events, 8, false).back() == 72);
        CHECK(valuesOn(events, 8, true) == std::vector<int>(9, 9));
    }
}

TEST_CASE("an edit and a Track Lock switch in one block wait for the next column, and so do two switches")
{
    SUBCASE("an edit and off in one block")
    {
        SameNotesPatternPlays session;
        session.changePitch(0, 8, 72);
        session.change(switchTrackLockOff());
        session.render(stepCount - 4);
        CHECK(session.pitchesOn(0) == std::vector<int>(stepCount - 4, 60));
        CHECK(session.pitchesOn(8) == std::vector<int>(stepCount - 4, 60));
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
        CHECK(session.pitchesOn(0) == std::vector<int>(stepCount - 4, 60));
        CHECK(session.pitchesOn(8) == std::vector<int>(stepCount - 4, 60));
        session.render(9);
        CHECK(session.pitchesOn(0).back() == 72);
        CHECK(session.pitchesOn(8).back() == 72);
        CHECK(session.instrumentsOn(0) == std::vector<int>(9, 1));
        CHECK(session.instrumentsOn(8) == std::vector<int>(9, 9));
    }
}

TEST_CASE("under Track Lock, an empty pattern moved in the column plays its new note only in the row where it stands now")
{
    Song song = makeNewSong();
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
    CHECK(stepsStartedOn(events, 8).empty());
    render(stepCount);
    CHECK(stepsStartedOn(events, 4) == std::vector{31});
    CHECK(stepsStartedOn(events, 8).empty());
    CHECK(valuesOn(events, 4, true) == std::vector{1});
}

TEST_CASE("under Track Lock a song with one instrument keeps every track sounding after the mode goes on and Undo takes it back")
{
    Song song = makeNewSong();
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

TEST_CASE("under Track Lock, Undo past a switch of the mode may finish the column as it began or from the restored song")
{
    SUBCASE("in a song with one column")
    {
        Song song = makeNewSong();
        for (Pattern& pattern : song.patterns)
            for (int track = 0; track < tracksInPattern; ++track)
                for (int step = 0; step < stepCount; ++step)
                    pattern.at({track, step}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}};
        Editor editor{song};
        REQUIRE(editor.apply(switchTrackLockOn({})).ok());
        Sequencer sequencer{48000};
        std::vector<NoteEvent> events;
        auto render = [&](int steps) {
            events.clear();
            sequencer.render(editor.song(), steps * stepFrames, events);
        };
        sequencer.play({0, 0});
        render(1);
        REQUIRE(editor.undo());
        render(1);
        bool asBegan = true;
        bool restored = true;
        for (int track = 0; track < trackCount; ++track) {
            asBegan = asBegan && valuesOn(events, track, true) == std::vector{track + 1};
            restored = restored && valuesOn(events, track, true) == std::vector{1};
        }
        CHECK((asBegan || restored));
    }

    // Pattern 0 stands in the first and third rows of two columns, with a note on every step of its first track.
    const auto sharedPatternSong = [] {
        Song song = songOf({.id = patternWithNumber(0)});
        for (int step = 0; step < stepCount; ++step)
            song.patterns.at(0).at({0, step}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}};
        song.order.at(0).at(2) = patternWithNumber(0);
        Column second;
        second.at(0) = patternWithNumber(0);
        second.at(2) = patternWithNumber(0);
        song.order.push_back(second);
        return song;
    };

    SUBCASE("two rows that share a pattern, and both Undo in one block after a new column began")
    {
        Editor editor{sharedPatternSong()};
        Sequencer sequencer{48000};
        std::vector<NoteEvent> events;
        auto render = [&](int steps) {
            events.clear();
            sequencer.render(editor.song(), steps * stepFrames, events);
        };
        sequencer.play({0, 0});
        render(4);
        REQUIRE(editor.apply(switchTrackLockOn({})).ok());
        render(1);
        REQUIRE(editor.apply(switchTrackLockOff()).ok());
        render(stepCount - 5);
        render(1);
        CHECK(valuesOn(events, 0, true) == std::vector{1});
        CHECK(valuesOn(events, 8, true) == std::vector{9});
        REQUIRE(editor.undo());
        REQUIRE(editor.undo());
        render(1);
        CHECK(valuesOn(events, 0, true) == std::vector{1});
        const std::vector<int> secondRow = valuesOn(events, 8, true);
        CHECK((secondRow == std::vector{1} || secondRow == std::vector{9}));
    }

    SUBCASE("the same, with one block between the two Undo")
    {
        Editor editor{sharedPatternSong()};
        Sequencer sequencer{48000};
        std::vector<NoteEvent> events;
        auto render = [&](int steps) {
            events.clear();
            sequencer.render(editor.song(), steps * stepFrames, events);
        };
        sequencer.play({0, 0});
        render(4);
        REQUIRE(editor.apply(switchTrackLockOn({})).ok());
        render(1);
        REQUIRE(editor.apply(switchTrackLockOff()).ok());
        render(stepCount - 5);
        render(1);
        REQUIRE(editor.undo());
        render(1);
        REQUIRE(editor.undo());
        render(1);
        CHECK(valuesOn(events, 0, true) == std::vector{1});
        const std::vector<int> secondRow = valuesOn(events, 8, true);
        CHECK((secondRow == std::vector{1} || secondRow == std::vector{9}));
    }

    SUBCASE("the same, with the column beginning between on and off")
    {
        Editor editor{sharedPatternSong()};
        Sequencer sequencer{48000};
        std::vector<NoteEvent> events;
        auto render = [&](int steps) {
            events.clear();
            sequencer.render(editor.song(), steps * stepFrames, events);
        };
        sequencer.play({0, 0});
        render(4);
        REQUIRE(editor.apply(switchTrackLockOn({})).ok());
        render(1);
        render(stepCount - 5);
        render(1);
        CHECK(valuesOn(events, 0, true) == std::vector{1});
        CHECK(valuesOn(events, 8, true) == std::vector{9});
        REQUIRE(editor.apply(switchTrackLockOff()).ok());
        render(1);
        REQUIRE(editor.undo());
        REQUIRE(editor.undo());
        render(1);
        CHECK(valuesOn(events, 0, true) == std::vector{1});
        const std::vector<int> secondRow = valuesOn(events, 8, true);
        CHECK((secondRow == std::vector{1} || secondRow == std::vector{9}));
    }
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

TEST_CASE("Track Lock off, Undo and off again in one block wait for the next column")
{
    SameNotesPatternPlays session;
    session.change(switchTrackLockOff());
    REQUIRE(session.editor.undo());
    session.change(switchTrackLockOff());
    session.render(1);
    session.changePitch(8, 8, 72);
    session.render(stepCount - 5);
    CHECK(session.pitchesOn(8) == std::vector<int>(stepCount - 5, 60));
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
    CHECK(session.pitchesOn(8) == std::vector<int>(stepCount - 5, 60));
    session.render(9);
    CHECK(session.pitchesOn(8).back() == 72);
    CHECK(session.pitchesOn(0) == std::vector<int>(9, 60));
}
