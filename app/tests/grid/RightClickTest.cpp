#include "../HiddenWindow.h"
#include "TestGrid.h"

#include "keyboard/KeyboardArea.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
const Note low{.pitch = Pitch{48}, .instrument = InstrumentNumber{7}, .velocity = Velocity{90}, .glide = true};
const Note high{.pitch = Pitch{72}};
const Slot empty{Empty{}};
constexpr SlotPosition original{2, 2};

Slot higher(Note note, int semitones)
{
    note.pitch = Pitch{note.pitch.value() + semitones};
    return note;
}

juce::MouseWheelDetails notches(int count)
{
    return {.deltaX = 0,
            .deltaY = static_cast<float>(count) * 60.0f / 256.0f,
            .isReversed = false,
            .isSmooth = true,
            .isInertial = false};
}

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
    void leftClick(SlotPosition slot)
    {
        finger.held = Mods{Mods::leftButtonModifier};
        tap(slot);
        settle();
        finger.held = Mods{Mods::rightButtonModifier};
    }
    void turnWheel(SlotPosition over, int count)
    {
        finger.turnWheel(centreOf(over), notches(count));
        settle();
    }
    void checkSelected(SlotPosition slot) const
    {
        CHECK(context.workspace.selection() == SlotRect::single(slot));
        CHECK(context.workspace.cursor() == slot);
        CHECK(grid.shownPicture().selection == SlotRect::single(slot));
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

struct LastMessage final : Workspace::Listener {
    explicit LastMessage(Workspace& toHear) : workspace(toHear) { workspace.addListener(this); }
    ~LastMessage() override { workspace.removeListener(this); }
    void messageToShow(const juce::String& text) override { shown = text; }
    Workspace& workspace;
    juce::String shown;
};
} // namespace

TEST_CASE("a pen click erases what is in its slot, and moves neither the cursor, the selection nor the playhead")
{
    constexpr SlotRect several{.track = 2, .step = 2, .tracks = 3, .steps = 4};
    for (const auto& erased : {Slot{high}, Slot{Stop{}}, Slot{PatternBreak{}}})
        for (const auto slot : {SlotPosition{3, 4}, SlotPosition{6, 20}}) { // Inside the selection, and outside.
            GridWithSelectedNote t;
            t.finger.source = test::penSource().value();
            t.context.toggles.set(Toggle::tapMovesPlayhead, true);
            t.put(slot, erased);
            t.put({3, 3}, high);
            t.context.workspace.select(several);
            const auto before = t.slots();

            t.rightClick(slot);
            CHECK(t.slots().at(slot) == empty);
            CHECK(t.grid.shownPicture().slots.at(slot) == empty);
            CHECK(t.slots().at({3, 3}) == Slot{high});
            CHECK(t.slots().at(original) == Slot{low});
            CHECK(t.context.workspace.selection() == several);
            CHECK(t.context.workspace.cursor() == original);
            CHECK(t.context.workspace.playhead().step == 0);

            t.context.workspace.undo();
            CHECK(t.slots() == before);
        }
}

TEST_CASE("three right clicks in a row place three exact copies of a note or a stop, and the newest is selected")
{
    for (const auto& selected : {Slot{low}, Slot{Stop{}}}) {
        GridWithSelectedNote t;
        t.put(original, selected);
        t.context.toggles.set(Toggle::tapMovesPlayhead, true);
        t.context.toggles.set(Toggle::moveCursorAfterNote, true);
        t.context.workspace.setInstrument(InstrumentNumber{3}); // What a typed note would get.
        const auto places = {SlotPosition{2, 3}, SlotPosition{2, 9}, test::lastSlot};
        for (const auto place : places) {
            t.rightClick(place);
            CHECK(t.slots().at(place) == selected);
            t.checkSelected(place);
            CHECK(t.context.workspace.playhead().step == 0);
            CHECK(t.context.workspace.instrument() == InstrumentNumber{3});
        }
        CHECK(t.slots().at(original) == selected);

        t.context.workspace.undo(); // One click at a time.
        CHECK(t.slots().at(test::lastSlot) == empty);
        CHECK(t.slots().at({2, 9}) == selected);
        t.context.workspace.undo();
        CHECK(t.slots().at({2, 9}) == empty);
        CHECK(t.slots().at({2, 3}) == selected);
    }
}

TEST_CASE("a placed copy can be changed at once, and the next right click copies it as it is then")
{
    struct Way {
        std::string name;
        std::function<void(RightClickGrid&, SlotPosition, int semitones)> change;
    };
    const Way ways[] = {
        {"the wheel", [](RightClickGrid& t, SlotPosition slot, int semitones) { t.turnWheel(slot, semitones); }},
        {"a pen drag after the click",
         [](RightClickGrid& t, SlotPosition slot, int semitones) {
             const auto way = static_cast<float>(semitones) * 8.0f; // Pixels for each semitone.
             t.pressPen(slot);
             t.finger.dragTo(t.centreOf(slot).translated(0, semitones < 0 ? 2 - way : -2 - way));
             t.finger.release();
         }},
        {"the pitch buttons",
         [](RightClickGrid& t, SlotPosition, int semitones) { t.context.workspace.transpose(semitones); }},
    };
    for (const auto& way : ways)
        for (const auto isPlaying : {false, true}) {
            CAPTURE(way.name);
            CAPTURE(isPlaying);
            GridWithSelectedNote t;
            if (isPlaying)
                t.context.workspace.togglePlay();
            auto expected = t.slots();
            int semitones = 0;
            for (const auto& [slot, change] :
                 {std::pair{SlotPosition{2, 6}, 3}, {SlotPosition{2, 10}, -5}, {SlotPosition{9, 0}, 12}}) {
                t.rightClick(slot);
                expected.at(slot) = higher(low, semitones);
                CHECK(t.slots() == expected);

                way.change(t, slot, change);
                semitones += change;
                expected.at(slot) = higher(low, semitones);
                CHECK(t.slots() == expected);
                t.checkSelected(slot);
            }
            CHECK(t.context.workspace.isPlaying() == isPlaying);
        }
}

TEST_CASE("through a window of JUCE, right clicks and the wheel make a row of notes without a left click")
{
    GridWithSelectedNote t;
    test::HiddenWindow window{t.grid};
    window.button = Mods{Mods::rightButtonModifier};
    juce::int64 time = 5000;
    int semitones = 0;
    for (const auto slot : {SlotPosition{2, 6}, SlotPosition{2, 10}, SlotPosition{3, 14}}) {
        window.clickAt(t.grid, t.centreOf(slot), time += 100); // Faster than a double click.
        CHECK(t.slots().at(slot) == higher(low, semitones));
        window.turnWheelAt(t.grid, t.centreOf(slot), notches(1), time += 100);
        CHECK(t.slots().at(slot) == higher(low, ++semitones));
        t.checkSelected(slot);
    }
    CHECK(t.slots().at(original) == Slot{low});
    CHECK(t.slots().at({2, 6}) == higher(low, 1));
    CHECK(t.slots().at({2, 10}) == higher(low, 2));
}

TEST_CASE("Undo of a placed copy selects what was selected before the click, and Redo selects the copy again")
{
    for (const auto isPlaying : {false, true}) {
        GridWithSelectedNote t;
        if (isPlaying)
            t.context.workspace.togglePlay();
        auto& workspace = t.context.workspace;
        t.rightClick({2, 6});
        t.turnWheel({2, 6}, 2);
        t.rightClick({2, 10});
        const auto all = t.slots();

        workspace.undo();
        CHECK(t.slots().at({2, 10}) == empty);
        t.checkSelected({2, 6});
        workspace.undo();
        CHECK(t.slots().at({2, 6}) == Slot{low}); // The wheel is a step of its own.
        t.checkSelected({2, 6});
        workspace.undo();
        CHECK(t.slots().at({2, 6}) == empty);
        t.checkSelected(original);

        workspace.redo();
        t.checkSelected({2, 6});
        workspace.redo();
        t.checkSelected({2, 6});
        workspace.redo();
        t.checkSelected({2, 10});
        CHECK(t.slots() == all);

        workspace.undo();
        t.checkSelected({2, 6});
        t.rightClick({5, 5}); // The next copy is of what Undo has selected.
        CHECK(t.slots().at({5, 5}) == higher(low, 2));
    }
}

TEST_CASE("Undo of two equal stops placed in the same empty slot selects the stop that was copied last")
{
    RightClickGrid t;
    constexpr SlotPosition first{2, 2}, second{2, 8}, target{2, 14};
    t.put(first, Stop{});
    t.put(second, Stop{});
    t.context.workspace.select(SlotRect::single(first));
    t.rightClick(target);
    t.checkSelected(target);
    t.context.workspace.undo();
    CHECK(t.slots().at(target) == empty);
    t.checkSelected(first);

    t.context.workspace.select(SlotRect::single(second));
    t.rightClick(target);
    t.checkSelected(target);
    t.context.workspace.undo();
    CHECK(t.slots().at(target) == empty);
    t.checkSelected(second);

    t.context.workspace.redo();
    CHECK(t.slots().at(target) == Slot{Stop{}});
    t.checkSelected(target);
    t.context.workspace.undo();
    t.checkSelected(second);
}

TEST_CASE("Undo of two equal notes placed in the same empty slot selects the note that was copied last")
{
    RightClickGrid t;
    constexpr SlotPosition first{3, 2}, second{3, 8}, target{3, 14};
    t.put(first, low);
    t.put(second, low);
    t.context.workspace.select(SlotRect::single(first));
    t.rightClick(target);
    t.checkSelected(target);
    t.context.workspace.undo();
    CHECK(t.slots().at(target) == empty);
    t.checkSelected(first);

    t.context.workspace.select(SlotRect::single(second));
    t.rightClick(target);
    t.checkSelected(target);
    t.context.workspace.undo();
    CHECK(t.slots().at(target) == empty);
    t.checkSelected(second);

    t.context.workspace.redo();
    CHECK(t.slots().at(target) == Slot{low});
    t.checkSelected(target);
    t.context.workspace.undo();
    t.checkSelected(second);
}

TEST_CASE("Undo goes back along a branch of placed copies of equal stops to the slot selected last")
{
    RightClickGrid t;
    constexpr SlotPosition first{2, 2}, second{2, 8}, target{2, 14};
    t.put(first, Stop{});
    t.put(second, Stop{});
    t.context.workspace.select(SlotRect::single(first));
    t.rightClick(target); // A to C.
    t.finger.source = test::penSource().value();
    t.rightClick(target); // Erases the copy.
    CHECK(t.slots().at(target) == empty);
    t.context.workspace.select(SlotRect::single(second));
    t.rightClick(target); // B to C.
    t.context.workspace.undo(); // Takes back B to C.
    CHECK(t.slots().at(target) == empty);
    t.checkSelected(second);
    t.context.workspace.undo(); // Takes back the erasing.
    CHECK(t.slots().at(target) == Slot{Stop{}});
    t.checkSelected(second);
    t.leftClick(target);
    t.checkSelected(target);
    t.context.workspace.undo(); // Takes back A to C.
    CHECK(t.slots().at(target) == empty);
    t.checkSelected(first);
}

TEST_CASE("Redo of an ordinary Paste into the slot of a placed copy leaves the selection alone")
{
    RightClickGrid t;
    constexpr SlotPosition originalSlot{2, 2}, target{2, 8};
    t.put(originalSlot, Stop{});
    auto& workspace = t.context.workspace;
    workspace.select(SlotRect::single(originalSlot));
    workspace.copy();
    t.rightClick(target);
    workspace.undo();
    t.checkSelected(originalSlot);
    t.leftClick(target);
    workspace.paste();
    CHECK(t.slots().at(target) == Slot{Stop{}});
    workspace.undo();
    CHECK(t.slots().at(target) == empty);
    workspace.select(SlotRect::single(originalSlot));
    workspace.redo();
    CHECK(t.slots().at(target) == Slot{Stop{}});
    t.checkSelected(originalSlot);
}

TEST_CASE("records of placed copies whose steps are gone do not push out one that still counts")
{
    for (const bool hasOtherEdit : {false, true}) {
        CAPTURE(hasOtherEdit);
        RightClickGrid t;
        constexpr SlotPosition first{2, 2}, middle{2, 8}, target{2, 14}, spare{2, 26};
        t.put(first, Stop{});
        auto& workspace = t.context.workspace;
        workspace.select(SlotRect::single(first));
        t.rightClick(middle); // A to B.
        t.checkSelected(middle);
        for (int round = 0; round < 100; ++round) {
            CAPTURE(round);
            t.rightClick(target);
            workspace.undo();
            CHECK(t.slots().at(target) == empty);
            t.checkSelected(middle);
            if (hasOtherEdit) {
                REQUIRE(workspace.change(setSlot(workspace.shownPlace(), spare, Stop{})));
                workspace.undo();
                CHECK(t.slots().at(spare) == empty);
                t.checkSelected(middle);
            }
        }
        workspace.undo(); // Takes back A to B.
        CHECK(t.slots().at(middle) == empty);
        t.checkSelected(first);
    }
}

TEST_CASE("a placed copy that changes nothing gets no record, so Undo leaves the selection on it")
{
    RightClickGrid t;
    constexpr SlotPosition sourceNote{2, 3}, targetGap{2, 10}, targetNote{2, 11};
    SlotGrid pattern;
    pattern.at(sourceNote) = low;
    pattern.at(targetNote) = low;
    t.openPattern(pattern);
    constexpr SlotRect source{.track = 2, .step = 2, .tracks = 1, .steps = 2};
    constexpr SlotRect landed{.track = 2, .step = 10, .tracks = 1, .steps = 2};
    auto& workspace = t.context.workspace;
    workspace.select(source);
    const auto before = t.context.editor.snapshot();
    t.rightClick(targetGap);
    CHECK(t.context.editor.snapshot() == before);
    CHECK(workspace.selection() == landed);
    CHECK(workspace.cursor() == targetGap);
    workspace.undo();
    CHECK(workspace.selection() == landed);
    CHECK(workspace.cursor() == targetGap);
}

TEST_CASE("Undo of an earlier edit leaves the selection on a placed copy that changed nothing")
{
    RightClickGrid t;
    constexpr SlotPosition sourceNote{2, 3}, targetGap{2, 10}, targetNote{2, 11};
    constexpr SlotPosition extra{4, 4};
    SlotGrid pattern;
    pattern.at(sourceNote) = low;
    pattern.at(targetNote) = low;
    t.openPattern(pattern);
    constexpr SlotRect source{.track = 2, .step = 2, .tracks = 1, .steps = 2};
    constexpr SlotRect landed{.track = 2, .step = 10, .tracks = 1, .steps = 2};
    auto& workspace = t.context.workspace;
    REQUIRE(workspace.change(setSlot(workspace.shownPlace(), extra, Stop{})));
    workspace.select(source);
    const auto before = t.context.editor.snapshot();
    t.rightClick(targetGap);
    CHECK(t.context.editor.snapshot() == before);
    workspace.undo();
    CHECK(t.slots().at(extra) == empty);
    CHECK(workspace.selection() == landed);
    CHECK(workspace.cursor() == targetGap);
}

TEST_CASE("Undo and Redo keep the velocity for new notes when a placed copy selects a stop")
{
    RightClickGrid t;
    constexpr SlotPosition stopSlot{2, 4}, noteSlot{2, 5}, target{2, 2};
    t.put(stopSlot, Stop{});
    t.put(noteSlot, low); // Velocity 90.
    auto& workspace = t.context.workspace;
    workspace.select(SlotRect::single(stopSlot));
    workspace.setVelocity(Velocity{33});
    REQUIRE(workspace.velocity() == Velocity{33});
    constexpr SlotRect source{.track = 2, .step = 4, .tracks = 1, .steps = 2};
    constexpr SlotRect landed{.track = 2, .step = 2, .tracks = 1, .steps = 2};
    workspace.select(source);
    REQUIRE(workspace.velocity() == Velocity{33});

    t.rightClick(target);
    CHECK(t.slots().at({2, 3}) == Slot{low});
    CHECK(workspace.selection() == landed);
    CHECK(workspace.velocity() == Velocity{33});

    workspace.undo();
    CHECK(workspace.selection() == source);
    CHECK(workspace.velocity() == Velocity{33});
    workspace.redo();
    CHECK(workspace.selection() == landed);
    CHECK(workspace.velocity() == Velocity{33});
}

TEST_CASE("Undo and Redo read the velocity of the note under the cursor")
{
    GridWithSelectedNote t;
    auto& workspace = t.context.workspace;
    workspace.setVelocity(Velocity{33});
    CHECK(workspace.velocity() == Velocity{33});
    workspace.undo();
    CHECK(t.slots().at(original) == Slot{low});
    CHECK(workspace.velocity() == Velocity{90});
    workspace.redo();
    CHECK(t.slots().at(original) ==
          Slot{Note{.pitch = low.pitch, .instrument = low.instrument, .velocity = Velocity{33}, .glide = low.glide}});
    CHECK(workspace.velocity() == Velocity{33});
}

TEST_CASE("a wheel that comes back to where it was leaves no step, and Undo still selects the original")
{
    GridWithSelectedNote t;
    t.rightClick({2, 6});
    t.turnWheel({2, 6}, 1);
    t.turnWheel({2, 6}, -1);
    REQUIRE(t.slots().at({2, 6}) == Slot{low});
    t.context.workspace.undo();
    CHECK(t.slots().at({2, 6}) == empty);
    t.checkSelected(original);
}

TEST_CASE("Undo of a placed copy leaves a selection alone that was made since then")
{
    GridWithSelectedNote t;
    t.put({4, 4}, high);
    t.context.workspace.select(SlotRect::single(original));
    t.rightClick({2, 6});
    t.context.workspace.select(SlotRect::single({4, 4}));
    t.context.workspace.undo();
    CHECK(t.slots().at({2, 6}) == empty);
    t.checkSelected({4, 4});
    t.context.workspace.redo();
    CHECK(t.slots().at({2, 6}) == Slot{low});
    t.checkSelected({4, 4});
}

TEST_CASE("Undo and Redo of erasing a placed copy with the pen leave the selection alone")
{
    GridWithSelectedNote t;
    const auto before = t.slots();
    t.rightClick({2, 6});
    t.finger.source = test::penSource().value();
    t.rightClick({2, 6});
    t.context.workspace.undo();
    t.checkSelected({2, 6});
    t.context.workspace.redo();
    CHECK(t.slots() == before);
    t.checkSelected({2, 6});

    t.context.workspace.select(SlotRect::single(original));
    t.context.workspace.undo();
    CHECK(t.slots().at({2, 6}) == Slot{low});
    t.checkSelected(original);
}

TEST_CASE("Undo of another edit in the slot of a copy that is gone again does not move the selection")
{
    GridWithSelectedNote t;
    t.rightClick({2, 6});
    t.context.workspace.undo();
    t.context.workspace.select(SlotRect::single({2, 6}));
    t.context.workspace.enterNote(Pitch{60});
    t.context.workspace.undo();
    CHECK(t.slots().at({2, 6}) == empty);
    t.checkSelected({2, 6});
}

TEST_CASE("a pen click erases the new copy, and one Undo brings it back as the selection")
{
    for (const auto& selected : {Slot{low}, Slot{Stop{}}}) {
        GridWithSelectedNote t;
        t.put(original, selected);
        const auto before = t.slots();
        t.rightClick({5, 5});
        t.finger.source = test::penSource().value();
        t.finger.press(t.centreOf({5, 5}), 100);
        t.finger.release();
        t.settle();
        CHECK(t.slots() == before);
        t.checkSelected({5, 5});

        t.context.workspace.undo();
        CHECK(t.slots().at({5, 5}) == selected);
        t.checkSelected({5, 5});
        t.context.workspace.undo();
        CHECK(t.slots() == before);
        t.checkSelected(original);
    }
}

TEST_CASE("a drag with the middle button that begins on a new copy clones it")
{
    GridWithSelectedNote t;
    t.rightClick({2, 6});
    t.pressMiddle({2, 6});
    t.finger.dragTo(t.centreOf({2, 9}));
    t.finger.release();
    CHECK(t.slots().at({2, 6}) == Slot{low});
    CHECK(t.slots().at({2, 9}) == Slot{low});
    t.checkSelected({2, 9});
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
            const auto before = t.slots();
            const auto song = t.context.editor.snapshot();

            t.rightClick({5, 5});
            CHECK(t.slots().at({5, 5}) == selected);
            CHECK(t.grid.shownPicture().slots.at({5, 5}) == selected);
            CHECK(t.slots().at(original) == selected);
            t.checkSelected(selected == empty ? original : SlotPosition{5, 5});
            CHECK(t.context.workspace.isPlaying() == isPlaying);

            if (selected == empty) {
                CHECK(t.context.editor.snapshot() == song);
                continue;
            }
            t.context.workspace.undo();
            CHECK(t.slots() == before);
        }
}

TEST_CASE("with a stop selected, a pen click on a filled slot erases it, also the stop itself")
{
    RightClickGrid t;
    t.finger.source = test::penSource().value();
    t.put(original, Stop{});
    t.put({4, 4}, high);
    t.context.workspace.select(SlotRect::single(original));
    t.rightClick({4, 4});
    CHECK(t.slots().at({4, 4}) == empty);
    t.rightClick(original);
    CHECK(t.slots().at(original) == empty);
    t.rightClick({4, 4}); // Nothing is left to copy.
    CHECK(t.slots().at({4, 4}) == empty);
}

TEST_CASE("a pen click on an empty slot does nothing unless the selected slot shows a note or a stop")
{
    for (const auto& selected : {empty, Slot{PatternBreak{}}}) {
        RightClickGrid t;
        t.finger.source = test::penSource().value();
        t.put({5, 5}, high); // Was selected before, which makes no difference.
        t.context.workspace.select(SlotRect::single({5, 5}));
        t.put({4, 8}, selected);
        t.context.workspace.select(SlotRect::single({4, 8}));
        const auto before = t.slots();
        const auto song = t.context.editor.snapshot();
        t.rightClick({6, 6});
        CHECK(t.slots() == before);
        CHECK(t.context.editor.snapshot() == song);
        CHECK(t.context.workspace.selection() == SlotRect::single({4, 8}));
    }
}

TEST_CASE("when a copy is refused, the selection stays")
{
    test::TestGrid t;
    SlotGrid pattern;
    pattern.at(original) = high;
    t.openPattern(pattern);
    constexpr SlotRect source{.track = 2, .step = 1, .tracks = 1, .steps = 2};
    t.context.workspace.select(source);
    t.pressRight({5, stepCount - 1});
    t.finger.release();
    CHECK(t.slots() == pattern);
    CHECK(t.context.workspace.selection() == source);
}

TEST_CASE("a right click copies a single note whose instrument is missing, keeps its number, and is silent")
{
    const Note missing{.pitch = Pitch{60}, .instrument = InstrumentNumber{9}, .velocity = Velocity{90}, .glide = false};
    for (const bool isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        RightClickGrid t;
        SlotGrid pattern;
        pattern.at(original) = missing;
        t.openPattern(pattern);
        auto& workspace = t.context.workspace;
        workspace.select(SlotRect::single(original));
        if (isPlaying)
            workspace.togglePlay();
        LastMessage shown(workspace);
        const auto before = t.slots();
        t.rightClick({5, 5});
        CHECK(t.slots().at({5, 5}) == Slot{missing});
        CHECK(t.slots().at(original) == Slot{missing});
        t.checkSelected({5, 5});
        CHECK(shown.shown.isEmpty());
        CHECK_FALSE(t.soundsAfter(1000));
        CHECK(t.context.editor.canUndo());
        workspace.undo();
        CHECK(t.slots() == before);
        t.checkSelected(original);
        CHECK_FALSE(t.context.editor.canUndo());
    }
}

TEST_CASE("once the selected note is erased with the pen, there is nothing left to copy")
{
    GridWithSelectedNote t;
    t.finger.source = test::penSource().value();
    t.rightClick(original);
    t.rightClick({2, 6});
    t.rightClick(original);
    CHECK(t.slots().at({2, 6}) == empty);
    CHECK(t.slots().at(original) == empty);
}

TEST_CASE("a copy has what the selected note has now")
{
    GridWithSelectedNote t;
    t.context.workspace.transpose(5);
    t.context.workspace.setVelocity(Velocity{33});
    t.context.workspace.setGlideAtCursor(false);
    t.rightClick({2, 6});
    CHECK(t.slots().at({2, 6}) ==
          Slot{Note{.pitch = Pitch{53}, .instrument = InstrumentNumber{7}, .velocity = Velocity{33}, .glide = false}});
}

TEST_CASE("a right drag up from a break copies it, from an empty slot it clears, and it is never a click")
{
    GridWithSelectedNote t;
    const Slot mark{PatternBreak{}};
    t.put({4, 4}, mark);
    t.drag({4, 4}, {1, 5});
    CHECK(t.slots().at({4, 4}) == mark);
    CHECK(t.slots().at({1, 5}) == mark);

    t.put({6, 6}, high);
    auto expected = t.slots();
    expected.at({6, 6}) = Empty{};
    t.drag({5, 5}, {6, 6});
    CHECK(t.slots() == expected);
}

TEST_CASE("a right click that leaves its empty slot, or the grid, does nothing, also when it comes back")
{
    GridWithSelectedNote t;
    t.put({0, 4}, PatternBreak{});
    const auto before = t.slots();
    t.finger.press(t.centreOf({5, 5}));
    t.finger.dragTo(t.centreOf({5, 6}));
    t.finger.dragTo(t.centreOf({5, 5}));
    t.finger.release();
    for (const auto slot : {SlotPosition{0, 4}, SlotPosition{0, 5}}) { // Let go above the grid.
        t.finger.press(t.centreOf(slot));
        t.finger.releaseAt(t.centreOf(slot).withY(2));
    }
    CHECK(t.slots() == before);
    CHECK(t.context.workspace.selection() == SlotRect::single(original));
}

TEST_CASE("Escape takes a right click back")
{
    GridWithSelectedNote t;
    const auto before = t.slots();
    for (const auto slot : {original, SlotPosition{5, 5}}) {
        t.finger.press(t.centreOf(slot));
        t.type(juce::KeyPress{juce::KeyPress::escapeKey});
        t.finger.release();
    }
    CHECK(t.slots() == before);
}

TEST_CASE("clone clicks copy notes on release in either direction")
{
#if JUCE_MAC
    constexpr int cloneClicks[]{Mods::middleButtonModifier, Mods::leftButtonModifier | Mods::ctrlModifier};
#else
    constexpr int cloneClicks[]{Mods::middleButtonModifier};
#endif
    for (const int button : cloneClicks)
        for (const bool reverse : {false, true}) {
            GridWithSelectedNote t;
            constexpr SlotPosition target{5, 5};
            if (reverse)
                t.context.workspace.select(SlotRect::single(target));
            else
                t.put(target, high);
            const auto before = t.slots();
            t.finger.held = Mods{button};
            t.finger.press(t.centreOf(reverse ? original : target));
            CHECK(t.slots() == before);
            t.finger.release();
            auto expected = before;
            expected.at(target) = low;
            CHECK(t.slots() == expected);
            t.checkSelected(target);
            t.context.workspace.undo();
            CHECK(t.slots() == before);
        }
}

TEST_CASE("placing a copy sounds like typing it, and clicking the copy again is silent")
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
    KeyboardArea keyboard{t.context, [](char place) { return static_cast<char32_t>(place); }};
    bool isHeld = true;
    auto& keys = keyboard.windowKeys();
    keys.isKeyDown = [&](int) { return isHeld; };
    REQUIRE(keys.keyPressed(juce::KeyPress{'Z'}, nullptr));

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

TEST_CASE("while playing, a right click works in the column that was pressed, even if the song has moved on since")
{
    GridWithSelectedNote t;
    const auto first = t.context.workspace.shownPlace(), second = t.addColumn();
    const auto secondBefore = t.slotsAt(second);
    for (int click = 0; click < 2; ++click) {
        t.context.workspace.showPlace(first);
        t.finger.press(t.centreOf({3, 8}));
        t.playUntilHeard(second);
        t.finger.release();
        t.settle();
        CHECK(t.slotsAt(first).at({3, 8}) == (click == 0 ? Slot{low} : empty));
        CHECK(t.slotsAt(second) == secondBefore);
        CHECK(t.context.workspace.shownPlace() == second);
        CHECK(t.context.workspace.isPlaying());
        t.checkSelected({3, 8});
        t.playUntilHeard(first);
    }
}

TEST_CASE("a right click clears the target on release before a second click copies the source")
{
    constexpr SlotPosition target{5, 8};
    for (const bool erase : {false, true}) {
        RightClickGrid t;
        if (!erase)
            t.put(original, low);
        t.put(target, high);
        t.context.workspace.select(SlotRect::single(original));
        const auto before = t.slots();
        t.finger.press(t.centreOf(target));
        CHECK(t.slots() == before);
        t.finger.release();
        auto expected = before;
        expected.at(target) = empty;
        CHECK(t.slots() == expected);
        t.checkSelected(original);
        if (!erase) {
            t.rightClick(target);
            CHECK(t.slots().at(target) == Slot{low});
            t.checkSelected(target);
            t.context.workspace.undo();
        }
        CHECK(t.slots() == expected);
        t.checkSelected(original);
        t.context.workspace.undo();
        CHECK(t.slots() == before);
        t.checkSelected(original);
    }
}

TEST_CASE("Escape or a right drag back to the note cancels the erase click")
{
    for (const bool escape : {false, true}) {
        RightClickGrid t;
        t.put(original, low);
        const auto before = t.slots();
        t.finger.press(t.centreOf(original));
        if (escape)
            t.type(juce::KeyPress{juce::KeyPress::escapeKey});
        else
            t.finger.dragTo(t.centreOf({5, 8}));
        t.finger.releaseAt(t.centreOf(original));
        CHECK(t.slots() == before);
        t.checkSelected({0, 0});

        t.rightClick(original);
        CHECK(t.slots().at(original) == empty);
        t.context.workspace.undo();
        CHECK(t.slots() == before);
    }
}
