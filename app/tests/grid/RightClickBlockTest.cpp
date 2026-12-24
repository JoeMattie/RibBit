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
    SlotBlock blockAt(const SlotRect& rect) const { return copySlots(pattern(), rect); }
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
    const auto before = t.pattern();
    for (const auto slot : {SlotPosition{2, 6}, SlotPosition{5, 12}}) {
        t.rightClick(slot);
        CHECK(t.pattern().at(slot) == Slot{low});
        CHECK(t.pattern().at({slot.track, slot.step + 1}) == empty);
        CHECK(t.pattern().at({slot.track, slot.step + 3}) == stop);
        CHECK(t.blockAt(t.noteAndStop).slots == std::vector<Slot>{low, empty, empty, stop});
        CHECK(t.context.workspace.selection() == t.noteAndStop);
        CHECK(t.context.workspace.cursor() == SlotPosition{2, 2});
        CHECK(t.context.workspace.playhead().step == 0);
    }

    t.context.workspace.undo();
    CHECK(t.pattern().at({5, 12}) == empty);
    CHECK(t.pattern().at({5, 15}) == empty);
    CHECK(t.pattern().at({2, 6}) == Slot{low});
    t.context.workspace.undo();
    CHECK(t.pattern() == before);
}

TEST_CASE("a right click copies a block over several tracks, and its top left lands in the clicked slot")
{
    GridWithThreeTracks t;
    const auto before = t.pattern();
    t.rightClick({4, 20});
    CHECK(t.blockAt({.track = 4, .step = 20, .tracks = 3, .steps = 3}).slots == t.blockAt(t.threeTracks).slots);
    CHECK(t.pattern().at({4, 21}) == Slot{high});
    CHECK(t.pattern().at({6, 21}) == patternBreak);
    t.context.workspace.undo();
    CHECK(t.pattern() == before);
}

TEST_CASE("at the right and the lower edge, the part of the block that does not fit is left out")
{
    GridWithThreeTracks t;
    const auto original = t.blockAt(t.threeTracks).slots;
    auto expected = t.pattern();
    t.rightClick({6, 30});
    expected.at({6, 31}) = high; // The stop and the break fall off.
    expected.at({7, 30}) = low;
    CHECK(t.pattern() == expected);

    t.rightClick({4, 10}); // The next copy is whole again.
    CHECK(t.blockAt({.track = 4, .step = 10, .tracks = 3, .steps = 3}).slots == original);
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
        CHECK(t.pattern().at({5, 13}) == (erase ? empty : Slot{high}));
        CHECK(t.pattern().at({5, 15}) == stop);
        CHECK(t.pattern().at({5, 16}) == Slot{high});
    }
}

TEST_CASE("a block that lands partly on its original is read before anything is written")
{
    GridWithNoteAndStop t;
    t.put({2, 3}, high);
    t.rightClick({2, 4});
    CHECK(t.blockAt({.track = 2, .step = 2, .tracks = 1, .steps = 6}).slots ==
          std::vector<Slot>{low, high, low, high, empty, stop});
    CHECK(t.context.workspace.selection() == t.noteAndStop);
}

TEST_CASE("wherever it is clicked, a right click with several slots selected does what Copy and Paste do there")
{
    for (const auto erase : {true, false})
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; step += 5) {
                GridWithThreeTracks clicked, pasted;
                if (clicked.pattern().at({track, step}) != empty)
                    continue;
                for (auto* t : {&clicked, &pasted}) {
                    t->context.toggles.set(Toggle::pastedGapsErase, erase);
                    t->put({5, 22}, high);
                }
                clicked.rightClick({track, step});
                pasted.context.workspace.copy();
                pasted.context.workspace.select(SlotRect::single({track, step}));
                pasted.context.workspace.paste();
                const auto areSame = clicked.pattern() == pasted.pattern();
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
            const auto before = t.pattern();
            const auto song = t.context.editor.snapshot();
            t.rightClick({1, 1});
            CHECK(t.pattern() == before);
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
        auto expected = t.pattern();
        expected.at(slot) = Empty{};
        t.rightClick(slot);
        CHECK(t.pattern() == expected);
        CHECK(t.context.workspace.selection() == t.noteAndStop);
    }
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
    CHECK(t.pattern().at({0, 9}) == Slot{high});
    CHECK(t.pattern().at({0, 12}) == empty);
}

TEST_CASE("a block that a right click places makes no sound of its own, like a pasted one")
{
    for (const auto isPlaying : {false, true}) {
        GridWithNoteAndStop t;
        if (isPlaying)
            t.context.workspace.togglePlay();
        t.rightClick({5, 12});
        CHECK(t.pattern().at({5, 12}) == Slot{low});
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

TEST_CASE("after a right click puts another note under the cursor, the velocity slider follows it")
{
    GridWithBlock t{{.track = 2, .step = 2, .tracks = 1, .steps = 2}};
    const Note soft{.pitch = Pitch{60}, .velocity = Velocity{20}};
    const Note louder{soft.pitch, soft.instrument, Velocity{90}, soft.glide};
    t.put({2, 2}, low);
    t.put({2, 3}, soft);
    t.context.workspace.select({.track = 2, .step = 2, .tracks = 1, .steps = 2});
    const auto before = t.pattern();
    REQUIRE(t.context.workspace.cursor() == SlotPosition{2, 2});
    REQUIRE(t.context.workspace.velocity() == Velocity{90});

    t.rightClick({2, 1});
    CHECK(t.pattern().at({2, 1}) == Slot{low});
    CHECK(t.pattern().at({2, 2}) == Slot{soft});
    CHECK(t.context.workspace.velocity() == Velocity{20});

    t.context.workspace.setVelocity(Velocity{90});
    CHECK(t.pattern().at({2, 2}) == Slot{louder});
    CHECK(t.context.workspace.velocity() == Velocity{90});

    t.context.workspace.undo();
    CHECK(t.pattern().at({2, 2}) == Slot{soft});
    CHECK(t.context.workspace.velocity() == Velocity{20});
    t.context.workspace.undo();
    CHECK(t.pattern() == before);
    CHECK(t.context.workspace.velocity() == Velocity{90});
}

TEST_CASE("a block that puts a stop or an erased gap under the cursor leaves the velocity slider alone")
{
    for (const bool putsStop : {true, false}) {
        CAPTURE(putsStop);
        GridWithBlock t{{.track = 2, .step = 3, .tracks = 1, .steps = 2}};
        t.put({2, 3}, low);
        if (putsStop)
            t.put({2, 4}, stop);
        t.context.workspace.select({.track = 2, .step = 3, .tracks = 1, .steps = 2});
        REQUIRE(t.context.workspace.velocity() == Velocity{90});
        const Slot ended = putsStop ? Slot{stop} : Slot{empty};

        t.rightClick({2, 2});
        CHECK(t.pattern().at({2, 2}) == Slot{low});
        CHECK(t.pattern().at({2, 3}) == ended);
        CHECK(t.context.workspace.velocity() == Velocity{90});
    }
}
