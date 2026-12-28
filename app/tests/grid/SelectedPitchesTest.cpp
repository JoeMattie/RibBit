#include "TestGrid.h"

#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr int right = Mods::rightButtonModifier, shift = Mods::shiftModifier;
constexpr float oneSemitone = 8.0f; // How far the pointer goes for it.

constexpr SlotPosition dragged{3, 6}, laterOnItsTrack{3, 10}, lowest{1, 8}, highestInNextPattern{5, 7};
constexpr SlotRect selection{.track = 1, .step = 5, .tracks = 5, .steps = 7}; // Around these four.
constexpr SlotPosition outside{3, 20};

Note noteWith(int pitch)
{
    return {.pitch = Pitch{pitch}, .velocity = Velocity{90}, .glide = true};
}

// Every note in the rectangle, this much higher.
SlotGrid moved(SlotGrid slots, int semitones, const SlotRect& rect = selection)
{
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            if (auto* note = std::get_if<Note>(&slots.at({track, step})); note && rect.contains({track, step}))
                note->pitch = Pitch{note->pitch.value() + semitones};
    return slots;
}

// Four selected notes in two patterns, with gaps, a stop and a break between them, and two notes outside.
struct SelectionGrid : test::TestGrid {
    SelectionGrid()
    {
        put(dragged, noteWith(60));
        put(laterOnItsTrack, noteWith(64));
        put(lowest, noteWith(45));
        put(highestInNextPattern, noteWith(100));
        put({3, 8}, Stop{});
        put({2, 9}, PatternBreak{});
        put(outside, noteWith(70));
        put({0, 6}, noteWith(72));
        startAfresh(context.editor.song());
        context.workspace.select(selection);
    }

    void startAfresh(const Song& song) // With nothing to undo.
    {
        REQUIRE(context.editor.open(song).ok());
        settle();
    }

    // This far above the middle of the note. A little more than whole semitones is still the same pitch.
    void dragBy(int semitones, int keys = 0, SlotPosition from = dragged)
    {
        finger.held = Mods{right | keys};
        const auto way = static_cast<float>(semitones) + (semitones < 0 ? -0.2f : 0.2f);
        finger.dragTo(centreOf(from).translated(0, -way * oneSemitone));
    }
    void turnWheel(int notches, int keys = 0, SlotPosition over = dragged)
    {
        finger.turnWheel(centreOf(over),
                         {.deltaX = 0,
                          .deltaY = static_cast<float>(notches) * 60.0f / 256.0f,
                          .isReversed = false,
                          .isSmooth = true,
                          .isInertial = false},
                         Mods{keys});
        settle();
    }

    SlotGrid shown() const { return grid.shownPicture().slots; }
    int undoSteps()
    {
        int steps = 0;
        while (context.editor.canUndo() && ++steps < 50)
            context.workspace.undo();
        settle();
        return steps;
    }
};

// A whole drag, or one turn of the wheel.
struct Way {
    std::string name;
    std::function<void(SelectionGrid&, int steps, int keys, SlotPosition note)> move;
};
const std::vector<Way> bothWays{{"right drag",
                                 [](SelectionGrid& t, int steps, int keys, SlotPosition note) {
                                     t.pressRight(note);
                                     t.dragBy(steps, keys, note);
                                     t.finger.release();
                                 }},
                                {"wheel", [](SelectionGrid& t, int steps, int keys, SlotPosition note) {
                                     t.turnWheel(steps, keys, note);
                                 }}};
} // namespace

TEST_CASE("a right drag on a selected note moves all selected notes, in both patterns, and is one step to undo")
{
    SelectionGrid t;
    const auto before = t.slots();
    const auto cursor = t.context.workspace.cursor();
    t.pressRight(dragged);
    for (const int semitones : {1, 7, 2, 0, -3, 4}) {
        CAPTURE(semitones);
        t.dragBy(semitones);
        CHECK(t.shown() == moved(before, semitones));
        CHECK(t.slots() == before); // The song waits for the release.
    }
    t.finger.release();
    CHECK(t.slots() == moved(before, 4)); // Stops, the break, loudness, glide and all else are as they were.
    CHECK(t.shown() == moved(before, 4));
    CHECK(t.context.workspace.selection() == selection);
    CHECK(t.context.workspace.cursor() == cursor);

    t.context.workspace.undo();
    CHECK(t.slots() == before);
    CHECK_FALSE(t.context.editor.canUndo());
    t.context.workspace.redo();
    CHECK(t.slots() == moved(before, 4));
}

TEST_CASE("the wheel over a selected note moves all selected notes at each notch, and one run is one step to undo")
{
    SelectionGrid t;
    const auto before = t.slots();
    const auto cursor = t.context.workspace.cursor();
    int semitones = 0;
    for (const auto& [notches, keys] : {std::pair{1, 0}, {-2, 0}, {1, shift}, {3, 0}}) {
        t.turnWheel(notches, keys);
        semitones += notches * (keys == shift ? 12 : 1);
        CAPTURE(semitones);
        CHECK(t.slots() == moved(before, semitones));
        CHECK(t.shown() == t.slots());
    }
    CHECK(t.context.workspace.selection() == selection);
    CHECK(t.context.workspace.cursor() == cursor);
    CHECK(t.undoSteps() == 1);
    CHECK(t.slots() == before);
}

TEST_CASE("all selected notes stop when the first one reaches the lowest or the highest note, and octaves stay whole")
{
    struct Case {
        int steps, keys, semitones;
    };
    for (const auto& way : bothWays)
        for (const auto& [steps, keys, semitones] :
             {Case{30, 0, 120 - 100}, Case{-30, 0, 36 - 45}, Case{3, shift, 12}, Case{-3, shift, 0}}) {
            CAPTURE(way.name);
            CAPTURE(steps);
            SelectionGrid t;
            const auto before = t.slots();
            way.move(t, steps, keys, dragged);
            CHECK(t.slots() == moved(before, semitones));
            CHECK(t.context.editor.canUndo() == (semitones != 0));
        }
}

TEST_CASE("with Shift in the middle of a drag, all selected notes go on by octaves from where they are")
{
    SelectionGrid t;
    const auto before = t.slots();
    t.pressRight(dragged);
    t.dragBy(2);
    t.dragBy(3, shift);
    CHECK(t.shown() == moved(before, 14));
    t.dragBy(9, shift); // There is no room for a second octave.
    CHECK(t.shown() == moved(before, 14));
    t.dragBy(8);
    CHECK(t.shown() == moved(before, 13));
    t.finger.release();
    CHECK(t.slots() == moved(before, 13));
}

TEST_CASE("a note outside the selection moves alone, and the selected ones stay")
{
    for (const auto& way : bothWays)
        for (const auto note : {outside, SlotPosition{0, 6}}) {
            CAPTURE(way.name);
            SelectionGrid t;
            const auto before = t.slots();
            way.move(t, 5, 0, note);
            CHECK(t.slots() == moved(before, 5, SlotRect::single(note)));
            CHECK(t.context.workspace.selection() == selection);
        }
}

TEST_CASE("drums among the selected notes move too, which the transpose buttons leave alone")
{
    for (const auto& way : bothWays) {
        CAPTURE(way.name);
        SelectionGrid t;
        auto song = t.context.editor.song();
        song.instruments.push_back({.name = "Kick", .isDrum = true, .controls = {}});
        t.startAfresh(song);
        auto drum = noteWith(45);
        drum.instrument = InstrumentNumber{2};
        t.put(lowest, drum);
        const auto before = t.slots();
        way.move(t, 5, 0, dragged);
        CHECK(t.slots() == moved(before, 5));
    }
}

TEST_CASE("when the same pattern stands in two rows, each of its selected notes moves once")
{
    constexpr SlotPosition first{3, 6}, second{1, 8}; // In the upper row. The lower one shows them 4 tracks below.
    struct Case {
        std::string what;
        SlotRect selected;
        SlotPosition pulled;
        bool movesSecond = true;
    };
    for (const auto& way : bothWays)
        for (const auto& [what, selected, pulled, movesSecond] :
             {Case{"both rows, by the upper one", {.track = 0, .step = 5, .tracks = 8, .steps = 5}, {3, 6}},
              Case{"both rows, by the lower one", {.track = 0, .step = 5, .tracks = 8, .steps = 5}, {7, 6}},
              Case{"the upper row", {.track = 0, .step = 5, .tracks = 4, .steps = 5}, {3, 6}},
              Case{"one note in each row", {.track = 3, .step = 5, .tracks = 3, .steps = 5}, {3, 6}},
              Case{"one note in both rows", {.track = 3, .step = 6, .tracks = 5, .steps = 1}, {3, 6}, false}}) {
            CAPTURE(way.name);
            CAPTURE(what);
            SelectionGrid t;
            auto song = songWithFourPatterns();
            song.order.front().at(1) = song.order.front().at(0);
            t.startAfresh(song);
            t.put(first, noteWith(60));
            t.put(second, noteWith(45));
            t.startAfresh(t.context.editor.song());
            t.context.workspace.select(selected);
            const auto before = t.slots();
            REQUIRE(before.at({7, 6}) == Slot{noteWith(60)});

            way.move(t, 5, 0, pulled);
            for (const int row : {0, 1}) {
                CHECK(t.slots().at({first.track + 4 * row, first.step}) == Slot{noteWith(65)});
                CHECK(t.slots().at({second.track + 4 * row, second.step}) == Slot{noteWith(movesSecond ? 50 : 45)});
            }
            CHECK(t.shown() == t.slots());
            CHECK(t.undoSteps() == 1);
            CHECK(t.slots() == before);
        }
}

TEST_CASE("Escape brings back exactly what is there, also when another finger has changed the notes meanwhile")
{
    const std::vector<std::pair<std::string, std::function<void(SelectionGrid&)>>> changes{
        {"nothing", [](auto&) {}},
        {"+12 for all of them", [](auto& t) { t.context.workspace.transpose(12); }},
        {"another selected note", [](auto& t) { t.put(laterOnItsTrack, noteWith(50)); }},
        {"the dragged note", [](auto& t) { t.put(dragged, noteWith(50)); }},
        {"a selected note goes", [](auto& t) { t.put(lowest, Empty{}); }},
        {"a note outside", [](auto& t) { t.put(outside, Stop{}); }},
    };
    for (const auto& [what, change] : changes) {
        CAPTURE(what);
        SelectionGrid t;
        t.pressRight(dragged);
        t.dragBy(3);
        change(t);
        const auto song = t.context.editor.snapshot();
        t.dragBy(6);
        t.type(KeyPress{KeyPress::escapeKey});
        CHECK(t.shown() == t.slots());
        CHECK_FALSE(t.isSounding());
        t.dragBy(9); // The button is still down.
        t.finger.release();
        CHECK(t.shown() == t.slots());
        CHECK(t.context.editor.snapshot() == song); // The same one, so there is nothing more to undo either.
        CHECK(t.context.workspace.selection() == selection);
    }
}

TEST_CASE("the pitches that are shown are saved, also when another finger changes some of the notes during the drag")
{
    struct Case {
        std::string what;
        std::function<void(SelectionGrid&)> change;
        bool isLowestThere = true;
    };
    for (const auto& [what, change, isLowestThere] :
         {Case{"+12 for all of them", [](auto& t) { t.context.workspace.transpose(12); }},
          Case{"another selected note",
               [](auto& t) {
                   t.context.workspace.change(setPitches(0, {{laterOnItsTrack, Pitch{120}}, {lowest, Pitch{36}}}));
               }},
          Case{"Undo of what changed only one of them", [](auto& t) { t.context.workspace.undo(); }},
          Case{"a selected note goes",
               [](auto& t) { t.context.workspace.change(clearSlots(0, SlotRect::single(lowest))); }, false}})
        for (const auto gridHasHeardOfIt : {true, false}) {
            CAPTURE(what);
            CAPTURE(gridHasHeardOfIt);
            SelectionGrid t;
            t.context.workspace.change(setPitches(0, {{laterOnItsTrack, Pitch{67}}}));
            t.settle();
            auto expected = moved(t.slots(), 4);
            if (!isLowestThere)
                expected.at(lowest) = Empty{};

            t.pressRight(dragged);
            t.dragBy(4);
            change(t);
            const auto afterTheChange = t.slots();
            if (gridHasHeardOfIt) {
                t.settle();
                CHECK(t.shown() == expected);
            }
            t.dragBy(5);
            t.dragBy(4);
            CHECK(t.shown() == expected);
            t.finger.release();
            CHECK(t.shown() == expected);
            CHECK(t.slots() == expected);
            t.context.workspace.undo(); // Takes back the drag alone.
            CHECK(t.slots() == afterTheChange);
        }
}

TEST_CASE("when the note under the pointer goes during the drag, the other selected notes stay as they are")
{
    SelectionGrid t;
    t.pressRight(dragged);
    t.dragBy(3);
    t.put(dragged, Empty{});
    const auto song = t.context.editor.snapshot();
    CHECK(t.shown() == t.slots());
    t.dragBy(6);
    CHECK(t.shown() == t.slots());
    t.finger.release();
    CHECK(t.context.editor.snapshot() == song);
}

TEST_CASE("another selection between two notches begins another run of the wheel, which moves only those notes")
{
    SelectionGrid t;
    const auto before = t.slots();
    t.turnWheel(2);
    t.context.workspace.select(SlotRect::single(dragged));
    t.turnWheel(3);
    const auto after = moved(moved(before, 2), 3, SlotRect::single(dragged));
    CHECK(t.slots() == after);
    t.context.workspace.select(SlotRect::single(outside));
    t.turnWheel(1); // The same note alone, but not because it is selected.
    CHECK(t.slots() == moved(after, 1, SlotRect::single(dragged)));
    CHECK(t.undoSteps() == 2);
    CHECK(t.slots() == before);
}

TEST_CASE("only the note under the pointer sounds while all selected notes move")
{
    constexpr int frames = 44100 / 4;
    for (const bool isWheel : {false, true}) {
        CAPTURE(isWheel);
        SelectionGrid several, alone;
        alone.context.workspace.select(SlotRect::single({9, 9}));
        for (auto* t : {&several, &alone}) {
            if (!isWheel)
                t->pressRight(dragged);
            isWheel ? t->turnWheel(5) : t->dragBy(5);
        }
        const auto heard = alone.hear(frames);
        CHECK(test::loudest(heard) > 0.001f);
        const bool isSame = several.hear(frames) == heard; // Without printing thousands of samples.
        CHECK(isSame);
        isWheel ? several.finger.leave() : several.finger.release();
        CHECK_FALSE(several.isSounding());
    }
}
