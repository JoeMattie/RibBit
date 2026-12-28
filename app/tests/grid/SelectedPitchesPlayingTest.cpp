#include "SongGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using test::areSame;
using test::dragged;
using test::playsLike;
using test::SongGrid;
using test::twoSteps;

namespace {
// Several selected notes, one of them the dragged one, all this much higher than at the start.
struct SelectedNotes {
    std::string what;
    std::function<Song(int semitones)> song;
    SlotRect selection;
};

// Two that sound one after the other on the dragged track, and one in the next pattern. A long note is not selected.
Song songOverTwoPatterns(int semitones)
{
    auto song = songWithFourPatterns();
    SlotGrid slots;
    slots.at(dragged) = Note{.pitch = Pitch{60 + semitones}};
    slots.at({dragged.track, 8}) = Note{.pitch = Pitch{67 + semitones}};
    slots.at({dragged.track, 12}) = Stop{};
    slots.at({6, 6}) = Note{.pitch = Pitch{52 + semitones}};
    slots.at({0, 0}) = Note{.pitch = Pitch{48}};
    test::fillColumn(song, 0, slots);
    return song;
}

Song songWithOnePatternInTwoRows(int semitones)
{
    auto song = songWithFourPatterns();
    song.order.front().at(1) = song.order.front().at(0);
    auto& pattern = *song.findPattern(song.order.front().at(0).value());
    pattern.at(dragged) = Note{.pitch = Pitch{60 + semitones}};
    pattern.at({dragged.track, 8}) = Note{.pitch = Pitch{67 + semitones}};
    pattern.at({1, 6}) = Note{.pitch = Pitch{52 + semitones}};
    return song;
}

const std::vector<SelectedNotes> selections{
    {"over two patterns", songOverTwoPatterns, {.track = 3, .step = 4, .tracks = 4, .steps = 5}},
    {"one pattern in two rows, both selected", songWithOnePatternInTwoRows,
     {.track = 0, .step = 4, .tracks = 8, .steps = 5}},
    {"one pattern in two rows, the upper one selected", songWithOnePatternInTwoRows,
     {.track = 0, .step = 4, .tracks = 4, .steps = 5}},
};
} // namespace

TEST_CASE("the song plays all selected notes at the pitches of the drag, whether it played before or not")
{
    for (const auto& [what, song, selection] : selections)
        for (const auto isPlaying : {true, false}) {
            CAPTURE(what);
            CAPTURE(isPlaying);
            SongGrid t{song(0)};
            t.context.workspace.select(selection);
            if (isPlaying)
                t.context.workspace.togglePlay();
            t.hear(twoSteps);
            const auto before = t.context.editor.snapshot();
            t.pressRight(dragged);
            t.dragUp(5.2f);
            t.context.workspace.letGoOfNotes(); // So that only the song is heard. The drag goes on.
            CHECK(playsLike(t, song(5)));
            t.dragUp(-3.2f);
            CHECK(playsLike(t, song(-3)));
            CHECK(t.context.editor.snapshot() == before);
            t.finger.release();
            CHECK(t.context.editor.song() == song(-3));
            CHECK(playsLike(t, song(-3)));
            t.context.workspace.undo();
            CHECK_FALSE(t.context.editor.canUndo());
            CHECK(t.context.editor.song() == song(0));
        }
}

TEST_CASE("the wheel moves all selected notes while the song plays")
{
    for (const auto& [what, song, selection] : selections) {
        CAPTURE(what);
        SongGrid t{song(0)};
        t.context.workspace.select(selection);
        t.context.workspace.togglePlay();
        t.hear(twoSteps);
        const juce::MouseWheelDetails notch{
            .deltaX = 0, .deltaY = 60.0f / 256.0f, .isReversed = false, .isSmooth = true, .isInertial = false};
        for (int turn = 0; turn < 3; ++turn) {
            t.finger.turnWheel(t.centreOf(dragged), notch);
            t.hear(twoSteps);
        }
        CHECK(t.context.editor.song() == song(3));
        CHECK(playsLike(t, song(3)));
        t.context.workspace.undo();
        CHECK_FALSE(t.context.editor.canUndo());
        CHECK(t.context.editor.song() == song(0));
    }
}

TEST_CASE("a drag of several notes ends in the column where it began, also when the song has moved on")
{
    const auto twoColumns = [](int semitones) {
        auto song = songOverTwoPatterns(semitones);
        test::fillColumn(song, test::appendColumn(song), slotsOf(songOverTwoPatterns(0), makeNewSong().order.front()));
        return song;
    };
    for (const auto isLetGo : {true, false}) {
        CAPTURE(isLetGo);
        SongGrid t{twoColumns(0)};
        t.context.workspace.select(selections.front().selection);
        t.context.workspace.togglePlay();
        t.pressRight(dragged);
        t.dragUp(5.2f);
        t.playUntilHeard(1);
        t.dragUp(7.2f);
        if (!isLetGo)
            t.type(KeyPress::escapeKey);
        t.finger.release();
        CHECK(t.context.editor.song() == twoColumns(isLetGo ? 7 : 0));
        CHECK(t.context.editor.canUndo() == isLetGo);
        t.context.workspace.showPlace(0);
        CHECK(playsLike(t, twoColumns(isLetGo ? 7 : 0)));
    }
}

TEST_CASE("when an edit from elsewhere changes one of several dragged notes, the song still plays what is shown")
{
    SongGrid t{songOverTwoPatterns(0)};
    t.context.workspace.select(selections.front().selection);
    t.context.workspace.togglePlay();
    t.hear(twoSteps);
    t.pressRight(dragged);
    t.dragUp(5.2f);
    t.put({6, 6}, Note{.pitch = Pitch{80}});
    CHECK(playsLike(t, songOverTwoPatterns(5)));
    t.finger.release();
    CHECK(t.context.editor.song() == songOverTwoPatterns(5));

    t.pressRight(dragged);
    t.dragUp(5.2f);
    t.put({6, 6}, Note{.pitch = Pitch{80}});
    const auto afterTheEdit = t.context.editor.song();
    t.type(KeyPress::escapeKey);
    CHECK(t.context.editor.song() == afterTheEdit);
    CHECK(playsLike(t, afterTheEdit));
}

TEST_CASE("when the note under the pointer goes during the drag, the song plays the other ones as it holds them")
{
    SongGrid t{songOverTwoPatterns(0)};
    t.context.workspace.select(selections.front().selection);
    t.context.workspace.togglePlay();
    t.hear(twoSteps);
    t.pressRight(dragged);
    t.dragUp(5.2f);
    t.put(dragged, Empty{});
    const auto afterTheEdit = t.context.editor.song();
    CHECK(playsLike(t, afterTheEdit));
    t.dragUp(7.2f);
    CHECK(playsLike(t, afterTheEdit));
    t.finger.release();
    CHECK(t.context.editor.song() == afterTheEdit);
    CHECK(playsLike(t, afterTheEdit));
}

TEST_CASE("while the song plays, dragging several notes changes no sample of the tracks that are not selected")
{
    auto song = songOverTwoPatterns(0);
    for (const auto track : {dragged.track, 6})
        song.tracks.at(static_cast<size_t>(track)).volume = Volume{0};
    SongGrid untouched{song}, t{song};
    t.context.workspace.select(selections.front().selection);
    for (auto* grid : {&untouched, &t})
        grid->context.workspace.togglePlay();
    t.pressRight(dragged);
    for (const auto semitones : {1.2f, 5.2f, -7.2f}) {
        t.dragUp(semitones);
        const auto heard = untouched.hear(3 * twoSteps);
        CHECK(test::loudest(heard) > 0.001f);
        CHECK(areSame(t.hear(3 * twoSteps), heard));
    }
}
