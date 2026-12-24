#include "TestGrid.h"

#include "keyboard/KeyboardArea.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
const Note low{.pitch = Pitch{48}, .instrument = InstrumentNumber{7}, .velocity = Velocity{90}, .glide = true};
const Note high{.pitch = Pitch{72}};
const Slot empty{Empty{}};
constexpr SlotPosition original{2, 2};

struct RightClickGrid : test::SevenInstrumentGrid {
    RightClickGrid() { finger.held = Mods{Mods::rightButtonModifier}; }

    void rightClick(SlotPosition slot)
    {
        tap(slot);
        settle();
    }
    void selectWithLeftButton(SlotPosition from, SlotPosition to)
    {
        dragHolding(Mods::leftButtonModifier | Mods::shiftModifier, from, to);
    }
    // A timer ends a beat, so it takes real time, however much sound is made meanwhile.
    static void waitForABeat()
    {
        juce::Timer::callPendingTimersSynchronously();
        juce::Thread::sleep(600); // It lasts 500 ms at 120 beats per minute.
        juce::Timer::callPendingTimersSynchronously();
    }
    bool soundsAfter(int frames)
    {
        listen(frames);
        return listen(1000) > 0.001f;
    }
};

// One selected note, so that a right click on an empty slot has something to copy.
struct GridWithSelectedNote : RightClickGrid {
    GridWithSelectedNote()
    {
        put(original, low);
        context.workspace.select(SlotRect::single(original));
    }
};
} // namespace

TEST_CASE("a right click erases what is in its slot, and moves neither the cursor, the selection nor the playhead")
{
    constexpr SlotRect several{.track = 2, .step = 2, .tracks = 3, .steps = 4};
    for (const auto& erased : {Slot{high}, Slot{Stop{}}, Slot{PatternBreak{}}})
        for (const auto slot : {SlotPosition{3, 4}, SlotPosition{6, 20}}) { // Inside the selection, and outside.
            GridWithSelectedNote t;
            t.context.toggles.set(Toggle::tapMovesPlayhead, true);
            t.put(slot, erased);
            t.put({3, 3}, high);
            t.context.workspace.select(several);
            const auto before = t.pattern();

            t.rightClick(slot);
            CHECK(t.pattern().at(slot) == empty);
            CHECK(t.grid.shownPicture().pattern.at(slot) == empty);
            CHECK(t.pattern().at({3, 3}) == Slot{high});
            CHECK(t.pattern().at(original) == Slot{low});
            CHECK(t.context.workspace.selection() == several);
            CHECK(t.context.workspace.cursor() == original);
            CHECK(t.context.workspace.playhead().step == 0);

            t.context.workspace.undo();
            CHECK(t.pattern() == before);
        }
}

TEST_CASE("right clicks on empty slots place exact copies of the selected note or stop, one after the other")
{
    for (const auto& selected : {Slot{low}, Slot{Stop{}}}) {
        GridWithSelectedNote t;
        t.put(original, selected);
        t.context.toggles.set(Toggle::tapMovesPlayhead, true);
        t.context.toggles.set(Toggle::moveCursorAfterNote, true);
        t.context.workspace.setInstrument(InstrumentNumber{3}); // What a typed note would get.
        const auto places = {SlotPosition{2, 3}, SlotPosition{2, 9}, SlotPosition{7, 31}};
        for (const auto place : places) {
            t.rightClick(place);
            CHECK(t.pattern().at(place) == selected);
            CHECK(t.context.workspace.selection() == SlotRect::single(original));
            CHECK(t.context.workspace.cursor() == original);
            CHECK(t.context.workspace.playhead().step == 0);
        }
        CHECK(t.pattern().at(original) == selected);

        t.context.workspace.undo(); // One click at a time.
        CHECK(t.pattern().at({7, 31}) == empty);
        CHECK(t.pattern().at({2, 9}) == selected);
        t.context.workspace.undo();
        CHECK(t.pattern().at({2, 9}) == empty);
        CHECK(t.pattern().at({2, 3}) == selected);
    }
}

TEST_CASE("a right click on an empty slot copies a selected note or stop in one undo step, stopped and while playing")
{
    for (const auto isPlaying : {false, true})
        for (const auto& selected : {Slot{low}, Slot{Stop{}}, empty}) {
            RightClickGrid t;
            t.put(original, selected);
            t.context.workspace.select(SlotRect::single(original));
            if (isPlaying)
                t.context.workspace.togglePlay();
            const auto before = t.pattern();
            const auto song = t.context.editor.snapshot();

            t.rightClick({5, 5});
            CHECK(t.pattern().at({5, 5}) == selected);
            CHECK(t.grid.shownPicture().pattern.at({5, 5}) == selected);
            CHECK(t.pattern().at(original) == selected);
            CHECK(t.context.workspace.selection() == SlotRect::single(original));
            CHECK(t.context.workspace.cursor() == original);
            CHECK(t.context.workspace.isPlaying() == isPlaying);

            if (selected == empty) {
                CHECK(t.context.editor.snapshot() == song);
                continue;
            }
            t.context.workspace.undo();
            CHECK(t.pattern() == before);
        }
}

TEST_CASE("with a stop selected, a right click on a filled slot erases it, also the stop itself")
{
    RightClickGrid t;
    t.put(original, Stop{});
    t.put({4, 4}, high);
    t.context.workspace.select(SlotRect::single(original));
    t.rightClick({4, 4});
    CHECK(t.pattern().at({4, 4}) == empty);
    t.rightClick(original);
    CHECK(t.pattern().at(original) == empty);
    t.rightClick({4, 4}); // Nothing is left to copy.
    CHECK(t.pattern().at({4, 4}) == empty);
}

TEST_CASE("a right click on an empty slot does nothing unless the selected slot shows a note or a stop")
{
    for (const auto& selected : {empty, Slot{PatternBreak{}}}) {
        RightClickGrid t;
        t.put({5, 5}, high); // Was selected before, which makes no difference.
        t.context.workspace.select(SlotRect::single({5, 5}));
        t.put({4, 8}, selected);
        t.context.workspace.select(SlotRect::single({4, 8}));
        const auto before = t.pattern();
        const auto song = t.context.editor.snapshot();
        t.rightClick({6, 6});
        CHECK(t.pattern() == before);
        CHECK(t.context.editor.snapshot() == song);
        CHECK(t.context.workspace.selection() == SlotRect::single({4, 8}));
    }
}

TEST_CASE("once the selected note is erased, there is nothing left to copy")
{
    GridWithSelectedNote t;
    t.rightClick(original);
    t.rightClick({2, 6});
    t.rightClick(original);
    CHECK(t.pattern().at({2, 6}) == empty);
    CHECK(t.pattern().at(original) == empty);
}

TEST_CASE("a copy has what the selected note has now")
{
    GridWithSelectedNote t;
    t.context.workspace.transpose(5);
    t.context.workspace.setVelocity(Velocity{33});
    t.context.workspace.setGlideAtCursor(false);
    t.rightClick({2, 6});
    CHECK(t.pattern().at({2, 6}) ==
          Slot{Note{.pitch = Pitch{53}, .instrument = InstrumentNumber{7}, .velocity = Velocity{33}, .glide = false}});
}

TEST_CASE("with several slots selected, the note under the cursor is copied, also into the selection")
{
    GridWithSelectedNote t;
    t.put({3, 3}, high);
    t.selectWithLeftButton(original, {4, 6});
    const auto selected = t.context.workspace.selection();
    t.rightClick({3, 5});
    t.rightClick({7, 0});
    CHECK(t.pattern().at({3, 5}) == Slot{low});
    CHECK(t.pattern().at({7, 0}) == Slot{low});
    CHECK(t.context.workspace.selection() == selected);

    t.context.workspace.select(SlotRect::spanning({3, 2}, {4, 6})); // The cursor's slot is empty.
    t.rightClick({7, 1});
    CHECK(t.pattern().at({7, 1}) == empty);
}

TEST_CASE("a drag with the right button copies or draws a box, and neither erases nor places")
{
    GridWithSelectedNote t;
    t.put({4, 4}, high);
    t.drag({4, 4}, {4, 8});
    CHECK(t.pattern().at({4, 4}) == Slot{high});
    CHECK(t.pattern().at({4, 8}) == Slot{high});

    t.context.workspace.select(SlotRect::single(original));
    const auto before = t.pattern();
    t.drag({5, 5}, {6, 6});
    CHECK(t.pattern() == before);
    CHECK(t.context.workspace.selection() == SlotRect::spanning({5, 5}, {6, 6}));
}

TEST_CASE("a right click that leaves its slot does nothing, also when it comes back")
{
    GridWithSelectedNote t;
    t.put({4, 4}, high);
    t.put({0, 4}, high);
    const auto before = t.pattern();
    for (const auto slot : {SlotPosition{4, 4}, SlotPosition{5, 5}}) {
        t.finger.press(t.centreOf(slot));
        t.finger.dragTo(t.centreOf({slot.track, slot.step + 1}));
        t.finger.dragTo(t.centreOf(slot));
        t.finger.release();
    }
    for (const auto slot : {SlotPosition{0, 4}, SlotPosition{0, 5}}) { // Let go above the grid.
        t.finger.press(t.centreOf(slot));
        t.finger.releaseAt(t.centreOf(slot).withY(2));
    }
    CHECK(t.pattern() == before);
    CHECK(t.context.workspace.selection() == SlotRect::single(original));
}

TEST_CASE("Escape takes a right click back")
{
    GridWithSelectedNote t;
    const auto before = t.pattern();
    for (const auto slot : {original, SlotPosition{5, 5}}) {
        t.finger.press(t.centreOf(slot));
        t.type(juce::KeyPress{juce::KeyPress::escapeKey});
        t.finger.release();
    }
    CHECK(t.pattern() == before);
}

TEST_CASE("Ctrl with a click is a right click on a Mac, and a plain tap elsewhere")
{
#if JUCE_MAC
    constexpr bool isRightClick = true;
#else
    constexpr bool isRightClick = false;
#endif
    GridWithSelectedNote t;
    t.finger.held = Mods{Mods::leftButtonModifier | Mods::ctrlModifier};
    t.rightClick({5, 5});
    CHECK((t.pattern().at({5, 5}) == Slot{low}) == isRightClick);
    CHECK((t.context.workspace.selection() == SlotRect::single(original)) == isRightClick);
}

TEST_CASE("placing a copy sounds like typing it, and erasing is silent from the press on")
{
    for (const auto hearsTaps : {true, false}) { // That toggle is about choosing notes.
        GridWithSelectedNote t;
        t.context.toggles.set(Toggle::hearTappedNote, hearsTaps);
        t.finger.press(t.centreOf({5, 5}));
        CHECK_FALSE(t.isSounding());
        t.finger.release();
        CHECK(t.listen(2000) > 0.001f);
        t.waitForABeat();
        REQUIRE_FALSE(t.isSounding());

        t.finger.press(t.centreOf({5, 5}));
        CHECK_FALSE(t.isSounding());
        t.finger.release();
        CHECK_FALSE(t.isSounding());
    }
}

TEST_CASE("placing a copy of a stop makes no sound")
{
    RightClickGrid t;
    t.put(original, Stop{});
    t.context.workspace.select(SlotRect::single(original));
    t.rightClick({5, 5});
    CHECK(t.listen(2000) < 0.001f);
}

TEST_CASE("a copy of a stop that is placed while the song plays ends the note before it")
{
    for (const auto placesStop : {false, true}) {
        RightClickGrid t;
        t.put({5, 0}, high);
        t.put(original, Stop{});
        t.context.workspace.select(SlotRect::single(original));
        t.context.workspace.togglePlay();
        REQUIRE(t.listen(2000) > 0.001f);
        if (placesStop)
            t.rightClick({5, 4});
        CHECK(t.soundsAfter(3 * 5513));               // At step 4, just before the stop.
        CHECK(t.soundsAfter(5 * 5513) != placesStop); // At step 9, long after the stop and the fade.
    }
}

TEST_CASE("play ends the sound of a copy that has not finished its beat")
{
    GridWithSelectedNote t;
    t.rightClick({2, 20});
    REQUIRE(t.listen(2000) > 0.001f);
    t.context.workspace.togglePlay();
    CHECK_FALSE(t.soundsAfter(3000)); // The first steps are empty, and the fade is over by then.
}

TEST_CASE("letting go of a key does not end a copy that sounds for its beat on the same track")
{
    GridWithSelectedNote t;
    t.context.toggles.setComputerKeysPlayNotes(true);
    t.context.workspace.setWriting(false);
    KeyboardArea keyboard{t.context};
    bool isHeld = true;
    auto& keys = keyboard.windowKeys();
    keys.isKeyDown = [&](int) { return isHeld; };
    REQUIRE(keys.keyPressed(juce::KeyPress{'a'}, nullptr));

    t.rightClick({2, 6});
    isHeld = false;
    keys.keyStateChanged(false, nullptr);

    CHECK(t.soundsAfter(2 * 5513));
    t.waitForABeat();
    CHECK_FALSE(t.soundsAfter(5513)); // The fade is over too.
}

TEST_CASE("a copy that is placed while the song plays is heard at once")
{
    GridWithSelectedNote t;
    t.context.workspace.togglePlay();
    REQUIRE(t.listen(2000) < 0.001f); // The song is still on step 1, before its only note.
    t.rightClick({5, 5});
    CHECK(t.listen(2000) > 0.001f);
}

TEST_CASE("while playing, a right click works in the pattern that was pressed, even if the song has moved on since")
{
    GridWithSelectedNote t;
    const auto first = t.context.workspace.shownPatternId(), second = t.addPattern();
    const auto patternNow = [&](PatternId id) { return *t.context.editor.song().findPattern(id); };
    const auto secondBefore = patternNow(second);
    for (const auto& expected : {Slot{low}, empty}) { // Places a copy, and then erases it.
        t.context.workspace.showPattern(first, 0);
        t.finger.press(t.centreOf({3, 8}));
        t.playUntilHeard(second);
        t.finger.release();
        t.settle();
        CHECK(patternNow(first).at({3, 8}) == expected);
        CHECK(patternNow(second) == secondBefore);
        CHECK(t.context.workspace.shownPatternId() == second);
        CHECK(t.context.workspace.isPlaying());
        CHECK(t.context.workspace.selection() == SlotRect::single(original));
        t.playUntilHeard(first);
    }
}
