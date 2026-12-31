#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;

namespace {
const Note note{.pitch = Pitch{60}, .velocity = Velocity{90}, .glide = true};
constexpr SlotPosition origin{3, 6};

struct GridWithStop : test::TestGrid {
    GridWithStop()
    {
        put(origin, Stop{});
        tap(origin);
    }
    bool looksLike(const grid::GridPicture& picture) const
    {
        return grid::changedAreas(grid.slotPlaces(), picture, grid.shownPicture()).isEmpty();
    }

    // It has moved, and is still in the slot.
    void takeStop()
    {
        pressMiddle(origin);
        finger.dragTo(centreOf(origin) + juce::Point{5.0f, 2.0f});
    }
    void carryStopTo(SlotPosition slot)
    {
        takeStop();
        finger.dragTo(centreOf(slot));
    }
};

SlotGrid withStopAt(SlotGrid slots, SlotPosition slot)
{
    slots.at(slot) = Stop{};
    return slots;
}
} // namespace

TEST_CASE("a drag with the middle button copies a stop, which lands on any slot and is one undo step")
{
    for (const auto action : {DragAction::move, DragAction::copy}) // That button is about notes.
        for (const auto target :
             {SlotPosition{3, 7}, SlotPosition{3, 31}, SlotPosition{3, 0}, SlotPosition{7, 9}, SlotPosition{0, 6}}) {
            GridWithStop t;
            t.context.workspace.setDragAction(action);
            const auto before = t.slots();
            t.carryStopTo(target);
            CHECK(t.slots() == before); // The song waits for the release.
            t.finger.release();
            CHECK(t.slots() == withStopAt(before, target)); // The source stays.
            CHECK(t.context.workspace.selection() == SlotRect::single(target));
            t.context.workspace.undo();
            CHECK(t.slots() == before);
        }
}

TEST_CASE("dropping a stop on a softer note leaves the loudness of the next note alone")
{
    GridWithStop t;
    t.context.workspace.setVelocity(Velocity{90});
    constexpr SlotPosition target{5, 12};
    t.put(target, Note{.pitch = Pitch{72}, .velocity = Velocity{20}});
    t.carryStopTo(target);
    t.finger.release();
    CHECK(t.slots().at(target) == Slot{Stop{}});
    CHECK(t.context.workspace.selection() == SlotRect::single(target));
    CHECK(t.context.workspace.velocity() == Velocity{90});

    constexpr SlotPosition empty{6, 20};
    t.finger.held = juce::ModifierKeys::leftButtonModifier;
    t.tap(empty);
    t.context.workspace.enterNote(Pitch{60});
    CHECK(std::get<Note>(t.slots().at(empty)).velocity == Velocity{90});
}

TEST_CASE("the slot under the pointer shows where the stop will land")
{
    GridWithStop t;
    const auto before = t.grid.shownPicture();
    t.takeStop();
    CHECK(t.looksLike(before));
    for (const auto slot : {SlotPosition{3, 7}, SlotPosition{5, 20}, SlotPosition{0, 6}}) {
        t.finger.dragTo(t.centreOf(slot));
        CHECK(t.grid.shownPicture().slots == withStopAt(before.slots, slot));
        CHECK(t.grid.shownPicture().selection == SlotRect::single(slot));
    }
    t.finger.dragTo(t.centreOf(origin));
    CHECK(t.looksLike(before));
    t.finger.dragTo({9000, 100});
    CHECK(t.looksLike(before));
}

TEST_CASE("a stop can be dropped where only the release says it is")
{
    GridWithStop t;
    const auto before = t.slots();
    t.pressMiddle(origin);
    t.finger.releaseAt(t.centreOf({4, 9}));
    CHECK(t.slots() == withStopAt(before, {4, 9}));
}

TEST_CASE("up or down too, the middle button carries a stop, and the pen changes the pitch")
{
    GridWithStop t;
    const auto before = t.slots();
    t.takeStop();
    t.finger.dragTo(t.centreOf(origin) - juce::Point{0.0f, 10.0f}); // Enough for a semitone, and still in the slot.
    CHECK(t.grid.shownPicture().slots == before);
    t.finger.dragTo(t.centreOf({1, origin.step}));
    t.finger.release();
    CHECK(t.slots() == withStopAt(before, {1, origin.step}));

    t.context.workspace.undo();
    t.put(origin, note);
    t.pressPen(origin);
    t.finger.dragTo(t.centreOf(origin) - juce::Point{2.0f, 17.0f});
    t.finger.dragTo(t.centreOf({origin.track, 12}) - juce::Point{0.0f, 17.0f});
    t.finger.release();
    CHECK(t.slots().at({origin.track, 12}) == Slot{Empty{}}); // No stop.
    CHECK(std::get<Note>(t.slots().at(origin)).pitch == Pitch{62});
}

TEST_CASE("a dropped stop replaces a note or a break, and on another stop it changes nothing")
{
    constexpr SlotPosition target{5, 12};
    for (const auto& there : {Slot{Note{.pitch = Pitch{72}}}, Slot{PatternBreak{}}, Slot{Stop{}}}) {
        GridWithStop t;
        t.put(target, there);
        const auto before = t.slots();
        const auto song = t.context.editor.snapshot();
        t.carryStopTo(target);
        t.finger.release();
        CHECK(t.slots() == withStopAt(before, target));
        if (there == Slot{Stop{}}) {
            CHECK(t.context.editor.snapshot() == song);
            continue;
        }
        t.context.workspace.undo();
        CHECK(t.slots() == before);
    }
}

TEST_CASE("Escape, and letting go outside the grid or on the slot of the stop, change nothing")
{
    using End = std::function<void(GridWithStop&)>;
    const auto letGoAt = [](auto findPoint) { return End{[=](GridWithStop& t) { t.finger.releaseAt(findPoint(t)); }}; };
    const std::vector<End> ends{
        [](auto& t) {
            t.type(KeyPress{KeyPress::escapeKey});
            t.finger.release();
        },
        letGoAt([](auto& t) { return t.centreOf(origin); }),
        letGoAt([](auto& t) { return t.centreOf({0, 9}).withY(2); }), // The numbers of the steps.
        letGoAt([](auto& t) { return t.grid.slotPlaces().trackLabel(5).getCentre(); }),
        letGoAt([](auto&) { return juce::Point{9000.0f, 100.0f}; }),
        letGoAt([](auto&) { return juce::Point{100.0f, 9000.0f}; })};
    for (size_t i = 0; i < ends.size(); ++i) {
        CAPTURE(i);
        GridWithStop t;
        t.put({4, 9}, Note{});
        const auto before = t.grid.shownPicture();
        const auto song = t.context.editor.snapshot();
        t.carryStopTo({4, 9});
        REQUIRE_FALSE(t.looksLike(before));
        ends[i](t);
        CHECK(t.context.editor.snapshot() == song);
        CHECK(t.looksLike(before));
        CHECK(t.context.workspace.selection() == SlotRect::single(origin));
    }
}

TEST_CASE("pressing a stop, dragging it and dropping it are silent")
{
    GridWithStop t;
    t.pressMiddle(origin);
    CHECK_FALSE(t.isSounding());
    t.finger.dragTo(t.centreOf(origin) + juce::Point{5.0f, 0.0f});
    CHECK_FALSE(t.isSounding());
    t.finger.dragTo(t.centreOf({3, 9}));
    t.finger.release();
    CHECK_FALSE(t.isSounding());
}

TEST_CASE("while playing, a carried stop lands in the pattern where it was taken, even if the song has moved on since")
{
    GridWithStop t;
    const auto first = t.context.workspace.shownPlace(), second = t.addColumn();
    const auto firstBefore = t.slotsAt(first), secondBefore = t.slotsAt(second);
    t.carryStopTo({3, 8});
    t.playUntilHeard(second);
    CHECK(t.grid.shownPicture().slots == withStopAt(firstBefore, {3, 8}));
    t.finger.release();
    CHECK(t.slotsAt(first) == withStopAt(firstBefore, {3, 8}));
    CHECK(t.slotsAt(second) == secondBefore);
    CHECK(t.context.workspace.shownPlace() == second);
}

TEST_CASE("keys wait while a stop is carried")
{
    GridWithStop t;
    const auto before = t.slots();
    t.carryStopTo({3, 8});
    t.type(KeyPress{KeyPress::deleteKey});
    t.type(KeyPress{KeyPress::rightKey});
    t.finger.release();
    CHECK(t.slots() == withStopAt(before, {3, 8}));
}
