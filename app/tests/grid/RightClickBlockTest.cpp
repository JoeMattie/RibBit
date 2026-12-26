#include "TestGrid.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {
const Note low{.pitch = Pitch{48}, .instrument = InstrumentNumber{7}, .velocity = Velocity{90}, .glide = true};
const Note high{.pitch = Pitch{72}};
const Slot empty{Empty{}}, stop{Stop{}}, patternBreak{PatternBreak{}};

// Several slots are selected, and the finger is the right mouse button.
struct GridWithBlock : test::SevenInstrumentGrid {
    explicit GridWithBlock(const SlotRect& selected)
    {
        finger.held = juce::ModifierKeys::rightButtonModifier;
        context.workspace.select(selected);
    }

    void rightClick(SlotPosition slot)
    {
        tap(slot);
        settle();
    }
    bool soundsAfter(int frames)
    {
        listen(frames);
        return listen(1000) > 0.001f;
    }
    SlotBlock blockAt(const SlotRect& rect) const { return copySlots(slots(), rect); }
    void checkSelected(const SlotRect& block) const // As after a drag, with the cursor at its top left.
    {
        CHECK(context.workspace.selection() == block);
        CHECK(context.workspace.cursor() == SlotPosition{block.track, block.step});
        CHECK(grid.shownPicture().selection == block);
    }
};

// Two steps apart, so that there are gaps between them.
struct GridWithNoteAndStop : GridWithBlock {
    GridWithNoteAndStop() : GridWithBlock(noteAndStop)
    {
        put({2, 2}, low);
        put({2, 5}, stop);
    }
    static constexpr SlotRect noteAndStop{.track = 2, .step = 2, .tracks = 1, .steps = 4};
};

// A note, a glide note, a stop and a break on three tracks. The top left slot, where the cursor is, is empty.
struct GridWithThreeTracks : GridWithBlock {
    GridWithThreeTracks() : GridWithBlock(threeTracks)
    {
        put({1, 5}, high);
        put({2, 4}, low);
        put({2, 6}, stop);
        put({3, 5}, patternBreak);
    }
    static constexpr SlotRect threeTracks{.track = 1, .step = 4, .tracks = 3, .steps = 3};
};
} // namespace

TEST_CASE("a right click on an empty slot copies the selected note with its stop, one undo step for each click")
{
    GridWithNoteAndStop t;
    t.context.toggles.set(Toggle::tapMovesPlayhead, true);
    t.context.toggles.set(Toggle::moveCursorAfterNote, true);
    const auto before = t.slots();
    for (const auto slot : {SlotPosition{2, 6}, SlotPosition{5, 12}}) {
        t.rightClick(slot);
        CHECK(t.slots().at(slot) == Slot{low});
        CHECK(t.slots().at({slot.track, slot.step + 1}) == empty);
        CHECK(t.slots().at({slot.track, slot.step + 3}) == stop);
        CHECK(t.blockAt(t.noteAndStop).slots == std::vector<Slot>{low, empty, empty, stop});
        t.checkSelected({.track = slot.track, .step = slot.step, .tracks = 1, .steps = 4});
        CHECK(t.context.workspace.playhead().step == 0);
    }

    t.context.workspace.undo();
    CHECK(t.slots().at({5, 12}) == empty);
    CHECK(t.slots().at({5, 15}) == empty);
    CHECK(t.slots().at({2, 6}) == Slot{low});
    t.checkSelected({.track = 2, .step = 6, .tracks = 1, .steps = 4});
    t.context.workspace.undo();
    CHECK(t.slots() == before);
    t.checkSelected(t.noteAndStop);
}

TEST_CASE("a note with its stop: the wheel changes only the newest copy, and the next right click copies that")
{
    GridWithNoteAndStop t;
    auto expected = t.slots();
    int pitch = low.pitch.value();
    for (const auto slot : {SlotPosition{2, 6}, SlotPosition{2, 10}, SlotPosition{7, 0}}) {
        t.rightClick(slot);
        Note copy = low;
        copy.pitch = Pitch{pitch};
        expected.at(slot) = copy;
        expected.at({slot.track, slot.step + 3}) = stop;
        CHECK(t.slots() == expected);

        t.finger.turnWheel(t.centreOf(slot),
                           {.deltaX = 0,
                            .deltaY = 120.0f / 256.0f, // Two notches.
                            .isReversed = false,
                            .isSmooth = true,
                            .isInertial = false});
        pitch += 2;
        copy.pitch = Pitch{pitch};
        expected.at(slot) = copy;
        CHECK(t.slots() == expected);
    }
}

TEST_CASE("a right click copies a block over several tracks, and its top left lands in the clicked slot")
{
    GridWithThreeTracks t;
    const auto before = t.slots();
    t.rightClick({4, 20});
    CHECK(t.blockAt({.track = 4, .step = 20, .tracks = 3, .steps = 3}).slots == t.blockAt(t.threeTracks).slots);
    CHECK(t.slots().at({4, 21}) == Slot{high});
    CHECK(t.slots().at({6, 21}) == patternBreak);
    t.checkSelected({.track = 4, .step = 20, .tracks = 3, .steps = 3});
    t.context.workspace.undo();
    CHECK(t.slots() == before);
    t.checkSelected(t.threeTracks);
}

TEST_CASE("at the right and the lower edge, what does not fit is neither placed nor selected, nor copied next")
{
    struct Corner {
        SlotPosition clicked;
        int tracks, steps;
    };
    for (const auto& [clicked, tracks, steps] : {Corner{{4, stepCount - 2}, 3, 2}, Corner{{trackCount - 2, 20}, 2, 3},
                                                 Corner{{trackCount - 2, stepCount - 2}, 2, 2}}) {
        GridWithThreeTracks t;
        const auto before = t.slots();
        auto expected = before;
        for (int track = 0; track < tracks; ++track)
            for (int step = 0; step < steps; ++step)
                expected.at({clicked.track + track, clicked.step + step}) =
                    before.at({t.threeTracks.track + track, t.threeTracks.step + step});
        t.rightClick(clicked);
        CHECK(t.slots() == expected);
        t.checkSelected({.track = clicked.track, .step = clicked.step, .tracks = tracks, .steps = steps});

        for (int track = 0; track < tracks; ++track)
            for (int step = 0; step < steps; ++step)
                expected.at({8 + track, 10 + step}) = expected.at({clicked.track + track, clicked.step + step});
        t.rightClick({8, 10});
        CHECK(t.slots() == expected);
        t.checkSelected({.track = 8, .step = 10, .tracks = tracks, .steps = steps});

        t.context.workspace.undo();
        t.context.workspace.undo();
        CHECK(t.slots() == before);
        t.checkSelected(t.threeTracks);
    }
}

TEST_CASE("when only gaps of the block fit at the edge, the selection stays, so the next right click copies all of it")
{
    for (const auto erase : {true, false}) {
        GridWithBlock t{{.track = 2, .step = 1, .tracks = 2, .steps = 2}};
        t.context.toggles.set(Toggle::pastedGapsErase, erase);
        t.put({2, 2}, low);
        t.put({6, stepCount - 1}, high); // Under a gap of the block.
        t.rightClick({5, stepCount - 1});
        CHECK(t.slots().at({5, stepCount - 1}) == empty);
        CHECK(t.slots().at({6, stepCount - 1}) == (erase ? empty : Slot{high}));
        t.checkSelected({.track = 2, .step = 1, .tracks = 2, .steps = 2});

        t.rightClick({5, 10});
        CHECK(t.slots().at({5, 11}) == Slot{low});
        t.checkSelected({.track = 5, .step = 10, .tracks = 2, .steps = 2});
    }
}

TEST_CASE("gaps in a block that a right click places erase, unless that toggle is off")
{
    for (const auto erase : {true, false}) {
        GridWithNoteAndStop t;
        t.context.toggles.set(Toggle::pastedGapsErase, erase);
        t.put({5, 13}, high);
        t.put({5, 15}, high); // The stop lands here.
        t.put({5, 16}, high);
        t.rightClick({5, 12});
        CHECK(t.slots().at({5, 13}) == (erase ? empty : Slot{high}));
        CHECK(t.slots().at({5, 15}) == stop);
        CHECK(t.slots().at({5, 16}) == Slot{high});

        t.rightClick({8, 0}); // A note under a gap is selected with the copy, and copied with it.
        CHECK(t.blockAt({.track = 8, .step = 0, .tracks = 1, .steps = 4}).slots ==
              std::vector<Slot>{low, erase ? empty : Slot{high}, empty, stop});
    }
}

TEST_CASE("a block that lands partly on its original is read before anything is written")
{
    GridWithNoteAndStop t;
    t.put({2, 3}, high);
    t.rightClick({2, 4});
    CHECK(t.blockAt({.track = 2, .step = 2, .tracks = 1, .steps = 6}).slots ==
          std::vector<Slot>{low, high, low, high, empty, stop});
    t.checkSelected({.track = 2, .step = 4, .tracks = 1, .steps = 4});
}

TEST_CASE("wherever it is clicked, a right click with several slots selected does what Copy and Paste do there")
{
    for (const auto erase : {true, false})
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; step += 5) {
                GridWithThreeTracks clicked, pasted;
                if (clicked.slots().at({track, step}) != empty)
                    continue;
                for (auto* t : {&clicked, &pasted}) {
                    t->context.toggles.set(Toggle::pastedGapsErase, erase);
                    t->put({5, 22}, high);
                }
                clicked.rightClick({track, step});
                pasted.context.workspace.copy();
                pasted.context.workspace.select(SlotRect::single({track, step}));
                pasted.context.workspace.paste();
                const auto areSame = clicked.slots() == pasted.slots();
                CAPTURE(erase);
                CAPTURE(track);
                CAPTURE(step);
                CHECK(areSame);
            }
}

TEST_CASE("a selection without a note or a stop copies nothing, whatever its size, and makes no undo step")
{
    for (const auto& onlyContent : {empty, patternBreak})
        for (const auto& size : {SlotRect{.tracks = 1, .steps = 1}, SlotRect{.tracks = 1, .steps = 4},
                                 SlotRect{.tracks = 2, .steps = 4}}) {
            const SlotRect selected{.track = 4, .step = 10, .tracks = size.tracks, .steps = size.steps};
            GridWithBlock t{selected};
            t.put({1, 4}, high); // Within reach of four empty slots that land on step 2.
            t.put({4, 10}, onlyContent);
            const auto before = t.slots();
            const auto song = t.context.editor.snapshot();
            t.rightClick({1, 1});
            CHECK(t.slots() == before);
            CHECK(t.context.editor.snapshot() == song);
            CHECK(t.context.workspace.selection() == selected);
        }
}

TEST_CASE("one stop is enough for a block to be copied, with its gaps and END marks")
{
    GridWithBlock t{{.track = 4, .step = 10, .tracks = 1, .steps = 4}};
    t.put({1, 2}, high);
    t.put({4, 12}, stop);
    t.put({4, 13}, patternBreak);
    t.rightClick({1, 1});
    CHECK(t.blockAt({.track = 1, .step = 1, .tracks = 1, .steps = 4}).slots ==
          std::vector<Slot>{empty, empty, stop, patternBreak});
}

TEST_CASE("a right click on a filled slot erases that one slot, however many are selected")
{
    for (const auto slot : {SlotPosition{2, 5}, SlotPosition{6, 9}}) { // Inside the selection, and outside.
        GridWithNoteAndStop t;
        t.put({6, 9}, high);
        t.put({6, 10}, high);
        auto expected = t.slots();
        expected.at(slot) = Empty{};
        t.rightClick(slot);
        CHECK(t.slots() == expected);
        CHECK(t.context.workspace.selection() == t.noteAndStop);
    }
}

TEST_CASE("a second right click by mistake erases one note of the new block, or nothing where the block has a gap")
{
    GridWithNoteAndStop t;
    t.rightClick({5, 12});
    const auto placed = t.slots();
    t.rightClick({5, 12});
    CHECK(t.blockAt({.track = 5, .step = 12, .tracks = 1, .steps = 4}).slots ==
          std::vector<Slot>{empty, empty, empty, stop});
    t.checkSelected({.track = 5, .step = 12, .tracks = 1, .steps = 4});
    t.context.workspace.undo();
    CHECK(t.slots() == placed);
    t.checkSelected({.track = 5, .step = 12, .tracks = 1, .steps = 4});

    GridWithThreeTracks gapFirst;
    gapFirst.rightClick({4, 20});
    const auto song = gapFirst.context.editor.snapshot();
    gapFirst.rightClick({4, 20});
    CHECK(gapFirst.context.editor.snapshot() == song);
    gapFirst.checkSelected({.track = 4, .step = 20, .tracks = 3, .steps = 3});
    gapFirst.context.workspace.undo();
    gapFirst.checkSelected(gapFirst.threeTracks);
}

TEST_CASE("a right click that copies a block leaves alone what the Copy button holds")
{
    GridWithNoteAndStop t;
    t.put({7, 0}, high);
    t.context.workspace.select(SlotRect::single({7, 0}));
    t.context.workspace.copy();
    t.context.workspace.select(t.noteAndStop);
    t.rightClick({5, 12});
    t.context.workspace.select(SlotRect::single({0, 9}));
    t.context.workspace.paste();
    CHECK(t.slots().at({0, 9}) == Slot{high});
    CHECK(t.slots().at({0, 12}) == empty);
}

TEST_CASE("a block that a right click places makes no sound of its own, like a pasted one")
{
    for (const auto isPlaying : {false, true}) {
        GridWithNoteAndStop t;
        if (isPlaying)
            t.context.workspace.togglePlay();
        t.rightClick({5, 12});
        CHECK(t.slots().at({5, 12}) == Slot{low});
        CHECK(t.listen(2000) < 0.001f); // While playing, this is still step 1, which is empty.
    }
}

TEST_CASE("the song plays a block that a right click placed while it plays")
{
    GridWithBlock t{{.track = 2, .step = 2, .tracks = 1, .steps = 2}};
    t.put({2, 2}, high);
    t.context.workspace.togglePlay();
    REQUIRE(t.soundsAfter(5 * 5513));
    t.context.workspace.select(SlotRect::spanning({6, 20}, {6, 21}));
    t.put({6, 20}, stop);
    t.rightClick({2, 6});
    CHECK_FALSE(t.soundsAfter(3 * 5513)); // The copied stop has ended the note.
}

TEST_CASE("the velocity slider goes with the cursor to the placed block, and back with Undo")
{
    GridWithBlock t{SlotRect::single({2, 0})};
    const Note soft{.pitch = Pitch{60}, .velocity = Velocity{20}};
    t.put({2, 0}, low);
    t.put({2, 3}, soft);
    t.context.workspace.select(SlotRect::single({2, 3}));
    t.context.workspace.selectTrack(); // The cursor stays in the middle of it.
    const auto before = t.slots();
    REQUIRE(t.context.workspace.velocity() == Velocity{20});

    t.rightClick({5, 0});
    t.checkSelected(SlotRect::wholeTrack(5));
    CHECK(t.context.workspace.velocity() == Velocity{90});

    t.context.workspace.undo();
    CHECK(t.slots() == before);
    CHECK(t.context.workspace.selection() == SlotRect::wholeTrack(2));
    CHECK(t.context.workspace.cursor() == SlotPosition{2, 3});
    CHECK(t.context.workspace.velocity() == Velocity{20});
}

TEST_CASE("a placed block that begins with a stop or a gap leaves the velocity slider alone")
{
    for (const auto& first : {stop, empty}) {
        GridWithBlock t{{.track = 2, .step = 2, .tracks = 1, .steps = 2}};
        t.put({2, 2}, first);
        t.put({2, 3}, low);
        t.context.workspace.setVelocity(Velocity{33}); // For the next note, because there is none at the cursor.
        t.rightClick({2, 8});
        CHECK(t.slots().at({2, 9}) == Slot{low});
        t.checkSelected({.track = 2, .step = 8, .tracks = 1, .steps = 2});
        CHECK(t.context.workspace.velocity() == Velocity{33});
    }
}
