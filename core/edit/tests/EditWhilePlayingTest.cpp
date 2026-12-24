// What an edit of the song does to the notes of the pattern that is playing.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/playback/Sequencer.h"

#include <doctest/doctest.h>

#include <optional>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second.
constexpr Pitch lowNote{48};
constexpr Pitch highNote{72};
using Pitches = std::vector<int>;

/// 00 is empty, and 01 has a low note on step 1 and a high one on step 8. Both are in the song.
Editor emptyThenNotes()
{
    Editor editor;
    REQUIRE(editor.apply(setInOrder(0, patternWithNumber(0))).ok());
    REQUIRE(editor.apply(addPattern(1)).ok());
    REQUIRE(editor.apply(setSlot(patternWithNumber(1), {0, 0}, Note{.pitch = lowNote})).ok());
    REQUIRE(editor.apply(setSlot(patternWithNumber(1), {0, 7}, Note{.pitch = highNote})).ok());
    REQUIRE(patternsInOrder(editor.song()) == std::vector{patternWithNumber(0), patternWithNumber(1)});
    return editor;
}

/// The pitches that start during this many steps.
Pitches hear(Sequencer& sequencer, const Editor& editor, int steps)
{
    std::vector<NoteEvent> events;
    sequencer.render(editor.song(), steps * stepFrames, events);
    Pitches heard;
    for (const NoteEvent& event : events)
        if (const auto* start = std::get_if<NoteStart>(&event.action))
            heard.push_back(start->note.pitch.value());
    return heard;
}

} // namespace

TEST_CASE("a clone that plays ends its pass after Undo, and playback goes on in the order as it is then")
{
    for (const int undoAt : {1000, 6999, 7001, 31999}) {
        CAPTURE(undoAt);
        // 00 is empty, and 01 has one note, on step 8.
        Song song = makeNewSong();
        song.patterns.at(0).id = patternWithNumber(0);
        song.patterns.push_back({.id = patternWithNumber(1)});
        song.patterns.at(1).at({0, 7}) = Note{};
        song.order = {patternWithNumber(0), patternWithNumber(1)};
        Editor editor{song};
        REQUIRE(editor.apply(removeFromOrder(0)).ok());
        REQUIRE(editor.apply(copyPattern(patternWithNumber(1), 0)).ok());
        REQUIRE(patternsInOrder(editor.song()) == std::vector{patternWithNumber(0), patternWithNumber(1)});

        Sequencer sequencer(8000); // A step is 1000 samples long.
        sequencer.play({patternWithNumber(0), 0, 0});
        std::vector<int> starts;
        const auto play = [&](int from, int to) {
            std::vector<NoteEvent> events;
            sequencer.render(editor.song(), to - from, events);
            for (const NoteEvent& event : events)
                if (std::holds_alternative<NoteStart>(event.action))
                    starts.push_back(from + event.frame);
        };
        play(0, undoAt);
        REQUIRE(editor.undo());
        REQUIRE(patternsInOrder(editor.song()) == std::vector{patternWithNumber(1)});
        // The notes alone would not tell the clone from 01. It is no longer in the song, but it plays its last step.
        play(undoAt, 32000);
        CHECK(sequencer.position() == PlayPosition{.pattern = {}, .orderIndex = std::nullopt, .step = 31});
        play(32000, 32001);
        CHECK(sequencer.position() == PlayPosition{patternWithNumber(1), 0, 0});
        play(32001, 72000);
        CHECK(starts == std::vector{7000, 39000, 71000});
        CHECK(sequencer.position() == PlayPosition{patternWithNumber(1), 0, 7});
    }
}

TEST_CASE("undoing a clone does not take the notes out of the clone that plays")
{
    Editor editor = emptyThenNotes();
    REQUIRE(editor.apply(removeFromOrder(0)).ok());
    REQUIRE(editor.apply(copyPattern(patternWithNumber(1), 0)).ok());
    REQUIRE(editor.song().order.at(0) == patternWithNumber(0)); // The clone took the number of the empty one.

    Sequencer sequencer(48000);
    sequencer.play({patternWithNumber(0), 0, 0});
    CHECK(hear(sequencer, editor, 4) == Pitches{lowNote.value()});
    REQUIRE(editor.undo());
    CHECK(hear(sequencer, editor, stepCount - 4) == Pitches{highNote.value()});
    CHECK(hear(sequencer, editor, 1) == Pitches{lowNote.value()}); // Then 01, the only position that is left.
}

TEST_CASE("a clone that takes the number of the pattern that plays is not heard early")
{
    Editor editor = emptyThenNotes();
    Sequencer sequencer(48000);
    sequencer.play({patternWithNumber(0), 0, 0});
    CHECK(hear(sequencer, editor, 4).empty());

    REQUIRE(editor.apply(setInOrder(0, patternWithNumber(1))).ok());
    REQUIRE(editor.apply(copyPattern(patternWithNumber(1), 1)).ok());
    REQUIRE(editor.song().order.at(1) == patternWithNumber(0));
    CHECK(hear(sequencer, editor, stepCount - 4).empty());
    CHECK(hear(sequencer, editor, 8) == Pitches{lowNote.value(), highNote.value()});
}
