#include "TestGrid.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}};
const Mods plain{Mods::leftButtonModifier}, withShift{Mods::leftButtonModifier | Mods::shiftModifier};

// A place in a slot. Across and down go from 0 to 1, so the middle is at 0.5.
struct Spot {
    SlotPosition slot;
    float across = 0.5f, down = 0.5f;
};

struct BoxGrid : test::TestGrid {
    juce::Point<float> at(const Spot& spot) const
    {
        return grid.slotPlaces().slot(spot.slot).getRelativePoint(spot.across, spot.down);
    }

    // What the box selects. The slots that light up before the release have to be the same ones.
    SlotRect drawBox(const Spot& from, const Spot& to)
    {
        finger.press(at(from));
        finger.dragTo(at(to));
        const auto lit = grid.shownPicture().selection;
        finger.release();
        CHECK(context.workspace.selection() == lit);
        CHECK(context.workspace.cursor() == SlotPosition{lit.track, lit.step});
        return context.workspace.selection();
    }
};

SlotRect rect(int track, int step, int tracks, int steps)
{
    return {.track = track, .step = step, .tracks = tracks, .steps = steps};
}
} // namespace

TEST_CASE("a box leaves out the slots at its ends unless it covers the middle of them")
{
    struct Case {
        std::string name;
        Spot from, to;
        SlotRect expected;
    };
    // The near half of a slot is the half on the side of the rest of the box.
    const std::vector<Case> cases{
        {"right, far to far", {{3, 10}, 0.1f}, {{3, 14}, 0.9f}, rect(3, 10, 1, 5)},
        {"right, near to far", {{3, 10}, 0.9f}, {{3, 14}, 0.9f}, rect(3, 11, 1, 4)},
        {"right, far to near", {{3, 10}, 0.1f}, {{3, 14}, 0.1f}, rect(3, 10, 1, 4)},
        {"right, near to near", {{3, 10}, 0.9f}, {{3, 14}, 0.1f}, rect(3, 11, 1, 3)},

        {"left, far to far", {{3, 10}, 0.9f}, {{3, 6}, 0.1f}, rect(3, 6, 1, 5)},
        {"left, near to far", {{3, 10}, 0.1f}, {{3, 6}, 0.1f}, rect(3, 6, 1, 4)},
        {"left, far to near", {{3, 10}, 0.9f}, {{3, 6}, 0.9f}, rect(3, 7, 1, 4)},
        {"left, near to near", {{3, 10}, 0.1f}, {{3, 6}, 0.9f}, rect(3, 7, 1, 3)},

        {"down, far to far", {{3, 10}, 0.5f, 0.1f}, {{6, 10}, 0.5f, 0.9f}, rect(3, 10, 4, 1)},
        {"down, near to far", {{3, 10}, 0.5f, 0.9f}, {{6, 10}, 0.5f, 0.9f}, rect(4, 10, 3, 1)},
        {"down, far to near", {{3, 10}, 0.5f, 0.1f}, {{6, 10}, 0.5f, 0.1f}, rect(3, 10, 3, 1)},
        {"down, near to near", {{3, 10}, 0.5f, 0.9f}, {{6, 10}, 0.5f, 0.1f}, rect(4, 10, 2, 1)},

        {"up, far to far", {{3, 10}, 0.5f, 0.9f}, {{0, 10}, 0.5f, 0.1f}, rect(0, 10, 4, 1)},
        {"up, near to far", {{3, 10}, 0.5f, 0.1f}, {{0, 10}, 0.5f, 0.1f}, rect(0, 10, 3, 1)},
        {"up, far to near", {{3, 10}, 0.5f, 0.9f}, {{0, 10}, 0.5f, 0.9f}, rect(1, 10, 3, 1)},
        {"up, near to near", {{3, 10}, 0.5f, 0.1f}, {{0, 10}, 0.5f, 0.9f}, rect(1, 10, 2, 1)},

        {"down and right, with only the row left out", {{3, 10}, 0.1f, 0.9f}, {{6, 14}, 0.9f, 0.9f}, rect(4, 10, 3, 5)},
        {"up and left, with only the step left out", {{3, 10}, 0.1f, 0.9f}, {{1, 6}, 0.1f, 0.1f}, rect(1, 6, 3, 4)},
    };

    BoxGrid t;
    for (const auto held : {plain, withShift})
        for (const auto& [name, from, to, expected] : cases) {
            CAPTURE(name);
            t.finger.held = held;
            CHECK(t.drawBox(from, to) == expected);
        }
}

TEST_CASE("a box that covers the middle of no row or no step uses the one where the pointer is now")
{
    BoxGrid t;
    for (const auto side : {0.2f, 0.8f}) {
        CAPTURE(side);
        CHECK(t.drawBox({{3, 10}, 0.1f, side}, {{3, 14}, 0.9f, side}) == rect(3, 10, 1, 5));
        CHECK(t.drawBox({{3, 10}, 0.9f, side}, {{3, 6}, 0.1f, side}) == rect(3, 6, 1, 5));
        CHECK(t.drawBox({{3, 10}, side, 0.1f}, {{6, 10}, side, 0.9f}) == rect(3, 10, 4, 1));
        CHECK(t.drawBox({{3, 10}, side, 0.9f}, {{0, 10}, side, 0.1f}) == rect(0, 10, 4, 1));
    }

    // The hand was not quite steady, and the pointer ended in the next row or step.
    CHECK(t.drawBox({{3, 10}, 0.1f, 0.8f}, {{4, 14}, 0.9f, 0.2f}) == rect(4, 10, 1, 5));
    CHECK(t.drawBox({{4, 10}, 0.1f, 0.2f}, {{3, 14}, 0.9f, 0.8f}) == rect(3, 10, 1, 5));
    CHECK(t.drawBox({{3, 10}, 0.8f, 0.1f}, {{6, 11}, 0.2f, 0.9f}) == rect(3, 11, 4, 1));
    CHECK(t.drawBox({{3, 10}, 0.8f, 0.8f}, {{4, 11}, 0.2f, 0.2f}) == SlotRect::single({4, 11}));
}

TEST_CASE("the rule holds for a box between any two points, also outside the grid")
{
    const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};
    const auto reach = places.allSlots().expanded(60.0f);
    juce::Random dice{1};
    const auto anywhere = [&] {
        if (dice.nextInt(4) == 0) // Exactly on the middle of a slot, which counts as covering it.
            return places.slot({dice.nextInt(trackCount), dice.nextInt(stepCount)}).getCentre();
        return reach.getRelativePoint(dice.nextFloat(), dice.nextFloat());
    };
    const auto isBetween = [](float middle, float oneEnd, float otherEnd) {
        return std::min(oneEnd, otherEnd) <= middle && middle <= std::max(oneEnd, otherEnd);
    };

    for (int round = 0; round < 5000; ++round) {
        const auto start = anywhere(), now = anywhere();
        const auto selected = places.slotsInBox(start, now);
        const auto last = places.nearestSlot(now);
        REQUIRE(isInGrid(selected));
        REQUIRE(places.allSlots().expanded(0.01f).contains(places.box(start, now)));

        const auto coversRow = [&](int track) {
            return isBetween(places.slot({track, 0}).getCentreY(), start.y, now.y);
        };
        const auto coversStep = [&](int step) {
            return isBetween(places.slot({0, step}).getCentreX(), start.x, now.x);
        };
        int rows = 0, steps = 0;
        for (int track = 0; track < trackCount; ++track)
            rows += coversRow(track) ? 1 : 0;
        for (int step = 0; step < stepCount; ++step)
            steps += coversStep(step) ? 1 : 0;

        bool isRight = true;
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step) {
                const auto rowCounts = rows > 0 ? coversRow(track) : track == last.track;
                const auto stepCounts = steps > 0 ? coversStep(step) : step == last.step;
                isRight = isRight && selected.contains({track, step}) == (rowCounts && stepCounts);
            }
        CAPTURE(round);
        CHECK(isRight);
    }
}

TEST_CASE("with Shift, a box that starts on a filled slot always selects that slot")
{
    const SlotPosition start{3, 10};
    struct Drag {
        std::string name;
        Spot to;
        SlotRect expected;
    };
    // The far end keeps the rule about the middle.
    const std::vector<Drag> drags{
        {"right", {{3, 14}, 0.9f}, rect(3, 10, 1, 5)},
        {"right, short of the middle", {{3, 14}, 0.1f}, rect(3, 10, 1, 4)},
        {"left", {{3, 6}, 0.1f}, rect(3, 6, 1, 5)},
        {"left, short of the middle", {{3, 6}, 0.9f}, rect(3, 7, 1, 4)},
        {"down", {{6, 10}, 0.5f, 0.9f}, rect(3, 10, 4, 1)},
        {"down, short of the middle", {{6, 10}, 0.5f, 0.1f}, rect(3, 10, 3, 1)},
        {"up", {{0, 10}, 0.5f, 0.1f}, rect(0, 10, 4, 1)},
        {"up, short of the middle", {{0, 10}, 0.5f, 0.9f}, rect(1, 10, 3, 1)},
        {"down and right", {{6, 14}, 0.9f, 0.9f}, rect(3, 10, 4, 5)},
        {"up and left", {{1, 6}, 0.1f, 0.1f}, rect(1, 6, 3, 5)},
        {"right, a little into the next row", {{4, 14}, 0.9f, 0.2f}, rect(3, 10, 1, 5)},
        {"up, a little into the next step", {{0, 11}, 0.2f, 0.1f}, rect(0, 10, 4, 1)},
    };
    const std::vector<Spot> presses{{start, 0.1f}, {start, 0.9f}, {start, 0.5f, 0.1f}, {start, 0.5f, 0.9f}};

    for (const Slot& filled : {Slot{note}, Slot{Stop{}}, Slot{PatternBreak{}}}) {
        CAPTURE(filled.index());
        BoxGrid t;
        t.put(start, filled);
        t.finger.held = withShift;
        for (const auto& press : presses)
            for (const auto& [name, to, expected] : drags) {
                CAPTURE(press.across);
                CAPTURE(press.down);
                CAPTURE(name);
                CHECK(t.drawBox(press, to) == expected);
            }
        CHECK(t.slots().at(start) == filled);
    }
}

TEST_CASE("the box that is drawn holds the whole filled slot where it starts, until Escape")
{
    BoxGrid t;
    t.put({3, 10}, note);
    t.finger.held = withShift;
    const auto slot = t.grid.slotPlaces().slot({3, 10});
    const auto before = t.context.workspace.selection();

    t.finger.press(t.at({{3, 10}, 0.9f, 0.9f}));
    const auto right = t.at({{3, 14}, 0.9f, 0.9f}), upAndLeft = t.at({{1, 6}, 0.1f, 0.1f});
    t.finger.dragTo(right);
    CHECK(t.grid.shownPicture().selectionBox == juce::Rectangle<float>{slot.getTopLeft(), {right.x, slot.getBottom()}});
    t.finger.dragTo(upAndLeft);
    CHECK(t.grid.shownPicture().selectionBox == juce::Rectangle<float>{upAndLeft, slot.getBottomRight()});

    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK_FALSE(t.grid.shownPicture().selectionBox.has_value());
    CHECK(t.grid.shownPicture().selection == before);
    t.finger.release();
    CHECK(t.context.workspace.selection() == before);
}

TEST_CASE("a wobble inside one slot is a tap, even across its middle and with Shift")
{
    for (const auto held : {static_cast<int>(Mods::leftButtonModifier), Mods::leftButtonModifier | Mods::shiftModifier})
        for (const SlotPosition slot : {SlotPosition{2, 4}, SlotPosition{5, 9}}) {
            BoxGrid t;
            t.context.toggles.set(Toggle::tapMovesPlayhead, true);
            t.put({2, 4}, note);
            t.selectBox({6, 20}, {7, 22});
            t.finger.held = Mods{held};
            t.finger.press(t.at({slot, 0.05f, 0.05f}));
            t.finger.dragTo(t.at({slot, 0.95f, 0.95f}));
            CHECK_FALSE(t.grid.shownPicture().selectionBox.has_value());
            CHECK(t.context.workspace.selection() == rect(6, 20, 2, 3));

            t.finger.release();
            CHECK(t.context.workspace.selection() == SlotRect::single(slot));
            CHECK(t.context.workspace.playhead().step == slot.step); // A drag would not move it.
        }
}

TEST_CASE("the box follows the pointer inside a slot too, and slots light up as it covers their middle")
{
    BoxGrid t;
    const Spot start{{3, 10}, 0.1f, 0.2f};
    t.finger.press(t.at(start));
    struct Stage {
        float across;
        int steps;
    };
    for (const auto& [across, steps] : {Stage{0.4f, 2}, Stage{0.6f, 3}, Stage{0.45f, 2}}) {
        const Spot now{{3, 12}, across, 0.3f};
        t.finger.dragTo(t.at(now));
        CHECK(t.grid.shownPicture().selection == rect(3, 10, 1, steps));
        CHECK(t.grid.shownPicture().selectionBox == juce::Rectangle<float>{t.at(start), t.at(now)});
        CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
    }
    t.finger.releaseAt(t.at({{3, 12}, 0.55f, 0.3f})); // The release alone can say where it ends.
    CHECK(t.context.workspace.selection() == rect(3, 10, 1, 3));
    CHECK_FALSE(t.grid.shownPicture().selectionBox.has_value());
}

TEST_CASE("a box that leaves the grid ends at its edge")
{
    BoxGrid t;
    const auto edges = t.grid.slotPlaces().allSlots();
    const auto start = t.at({{3, 10}, 0.9f, 0.9f});
    t.finger.press(start);
    t.finger.dragTo({-400, -400});
    CHECK(t.grid.shownPicture().selection == rect(0, 0, 4, 11));
    CHECK(t.grid.shownPicture().selectionBox == juce::Rectangle<float>{edges.getTopLeft(), start});
    t.finger.dragTo({9000, 9000});
    CHECK(t.grid.shownPicture().selection == rect(4, 11, trackCount - 4, 21));
    CHECK(t.grid.shownPicture().selectionBox == juce::Rectangle<float>{start, edges.getBottomRight()});
    t.finger.release();
    CHECK(t.context.workspace.selection() == rect(4, 11, trackCount - 4, 21));
}

TEST_CASE("only a selection box draws a box, and it goes away when the press is cancelled")
{
    BoxGrid t;
    t.put({2, 2}, note);
    t.finger.press(t.centreOf({2, 2}));
    t.finger.dragTo(t.centreOf({5, 9}));
    CHECK_FALSE(t.grid.shownPicture().selectionBox.has_value());
    t.finger.release();

    t.finger.press(t.centreOf({3, 3}));
    t.finger.dragTo(t.centreOf({4, 4}));
    CHECK(t.grid.shownPicture().selectionBox.has_value());
    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK_FALSE(t.grid.shownPicture().selectionBox.has_value());
}

TEST_CASE("notes boxed from the near half of the empty slots beside them are pasted without extra gaps")
{
    const Note low{.pitch = Pitch{40}}, high{.pitch = Pitch{80}}, bystander{.pitch = Pitch{62}};
    // Empty slots at all four corners around the notes, which are in tracks 2 and 3 and steps 4 and 5.
    const std::vector<std::pair<Spot, Spot>> corners{{{{1, 3}, 0.9f, 0.9f}, {{4, 6}, 0.1f, 0.1f}},
                                                     {{{4, 6}, 0.1f, 0.1f}, {{1, 3}, 0.9f, 0.9f}},
                                                     {{{1, 6}, 0.1f, 0.9f}, {{4, 3}, 0.9f, 0.1f}},
                                                     {{{4, 3}, 0.9f, 0.1f}, {{1, 6}, 0.1f, 0.9f}}};
    for (const auto& [from, to] : corners) {
        BoxGrid t;
        REQUIRE(t.context.toggles.isOn(Toggle::pastedGapsErase)); // As the app starts.
        t.put({2, 4}, low);
        t.put({3, 5}, high);
        for (int track = 4; track < 8; ++track) // Where the block will land, and one slot more all round.
            for (int step = 19; step < 23; ++step)
                t.put({track, step}, bystander);
        auto expected = t.slots();

        CHECK(t.drawBox(from, to) == rect(2, 4, 2, 2));
        t.context.workspace.copy();
        t.tap({5, 20});
        t.context.workspace.paste();

        expected.at({5, 20}) = low;
        expected.at({6, 21}) = high;
        expected.at({5, 21}) = expected.at({6, 20}) = Empty{}; // Gaps between the notes still count.
        CHECK(t.slots() == expected);
    }
}
