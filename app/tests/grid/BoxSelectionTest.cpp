#include "Drawing.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}};
const Mods withShift{Mods::leftButtonModifier | Mods::shiftModifier};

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

constexpr SlotPosition boxStart{3, 10};

struct WayToDraw {
    std::string name;
    int held;
    Slot contents; // Of the slot where it starts.
};

const std::vector<WayToDraw>& waysToDraw()
{
    constexpr int left = Mods::leftButtonModifier, middle = Mods::middleButtonModifier, shift = Mods::shiftModifier;
    static const std::vector<WayToDraw> all{{"left with Shift, from an empty slot", left | shift, Empty{}},
                                            {"left with Shift, from a note", left | shift, note},
                                            {"middle, from an empty slot", middle, Empty{}},
                                            {"middle with Shift, from a note", middle | shift, note}};
    return all;
}

struct DrawnGrid : BoxGrid {
    explicit DrawnGrid(const WayToDraw& way)
    {
        put(boxStart, way.contents);
        selectBox({6, 20}, {7, 22});
        finger.held = Mods{way.held};
    }

    juce::Image image() const { return test::drawGrid(grid.shownPicture(), scale); }

    juce::Image imageOf(juce::Rectangle<float> area) const
    {
        return image().getClippedImage((area * scale).getSmallestIntegerContainer());
    }

    struct Pixels {
        int red = 0, green = 0;
    };

    // Among the slots. The number of the track beside them is green too. For a whole image, getPixelAt() is too slow.
    Pixels pixels() const
    {
        const auto drawn = imageOf(grid.slotPlaces().allSlots());
        const juce::Image::BitmapData data{drawn, juce::Image::BitmapData::readOnly};
        Pixels found;
        for (int y = 0; y < data.height; ++y)
            for (int x = 0; x < data.width; ++x) {
                const auto colour = data.getPixelColour(x, y);
                found.red += colour == look::colour::ribbitRed ? 1 : 0;
                found.green += colour == look::colour::ribbitGreen ? 1 : 0;
            }
        return found;
    }

    static juce::Colour colourAt(juce::Point<float> point, const juce::Image& image)
    {
        const auto pixel = (point * scale).toInt();
        return image.getPixelAt(pixel.x, pixel.y);
    }

    // Whether the line around the selected slots has this colour all the way. The cursor, in the first of them, has a
    // line of its own, so that part does not count.
    bool hasWholeEdge(juce::Colour colour) const
    {
        const auto drawn = image();
        const auto places = grid.slotPlaces();
        const auto line = places.slots(grid.shownPicture().selection).expanded(grid::outlineReach / 2);
        const auto cursor = places.slot(grid.shownPicture().cursor).expanded(grid::outlineReach);
        const auto fits = [&](juce::Point<float> point) {
            return cursor.contains(point) || colourAt(point, drawn) == colour;
        };
        constexpr float corner = 8.0f, onePixel = 1 / scale;
        for (auto x = line.getX() + corner; x < line.getRight() - corner; x += onePixel)
            if (!fits({x, line.getY()}) || !fits({x, line.getBottom()}))
                return false;
        for (auto y = line.getY() + corner; y < line.getBottom() - corner; y += onePixel)
            if (!fits({line.getX(), y}) || !fits({line.getRight(), y}))
                return false;
        return true;
    }

    static constexpr float scale = 2.0f;
};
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
    t.finger.held = withShift;
    for (const auto& [name, from, to, expected] : cases) {
        CAPTURE(name);
        CHECK(t.drawBox(from, to) == expected);
    }
}

TEST_CASE("a box that covers the middle of no row or no step uses the one where the pointer is now")
{
    BoxGrid t;
    t.finger.held = withShift;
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

        bool fits = true;
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step) {
                const auto rowCounts = rows > 0 ? coversRow(track) : track == last.track;
                const auto stepCounts = steps > 0 ? coversStep(step) : step == last.step;
                fits = fits && selected.contains({track, step}) == (rowCounts && stepCounts);
            }
        CAPTURE(round);
        CHECK(fits);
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

TEST_CASE("the box that is drawn holds the filled slot where it starts, until Escape")
{
    BoxGrid t;
    t.put({3, 10}, note);
    t.finger.held = withShift;
    const auto before = t.context.workspace.selection();

    t.finger.press(t.at({{3, 10}, 0.9f, 0.9f}));
    t.finger.dragTo(t.at({{3, 14}, 0.9f, 0.9f}));
    CHECK(t.grid.shownPicture().selection == rect(3, 10, 1, 5));
    t.finger.dragTo(t.at({{1, 6}, 0.1f, 0.1f}));
    CHECK(t.grid.shownPicture().selection == rect(1, 6, 3, 5));
    CHECK(t.grid.shownPicture().isBoxBeingDrawn);

    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK_FALSE(t.grid.shownPicture().isBoxBeingDrawn);
    CHECK(t.grid.shownPicture().selection == before);
    t.finger.release();
    CHECK(t.context.workspace.selection() == before);
}

TEST_CASE("a wobble inside one slot is a click, with Shift extending the selection")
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
            CHECK_FALSE(t.grid.shownPicture().isBoxBeingDrawn);
            CHECK(t.context.workspace.selection() == rect(6, 20, 2, 3));

            t.finger.release();
            if (t.finger.held.isShiftDown()) {
                CHECK(t.context.workspace.selection() == SlotRect::spanning({6, 20}, slot));
            } else {
                CHECK(t.context.workspace.selection() == SlotRect::single(slot));
                CHECK(t.context.workspace.playhead().step == slot.step);
            }
        }
}

TEST_CASE("slots light up as the box covers their middle, also while the pointer stays inside one slot")
{
    BoxGrid t;
    t.finger.held = withShift;
    t.finger.press(t.at({{3, 10}, 0.1f, 0.2f}));
    struct Stage {
        float across;
        int steps;
    };
    for (const auto& [across, steps] : {Stage{0.4f, 2}, Stage{0.6f, 3}, Stage{0.45f, 2}}) {
        t.finger.dragTo(t.at({{3, 12}, across, 0.3f}));
        CHECK(t.grid.shownPicture().selection == rect(3, 10, 1, steps));
        CHECK(t.grid.shownPicture().isBoxBeingDrawn);
        CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
    }
    t.finger.releaseAt(t.at({{3, 12}, 0.55f, 0.3f})); // The release alone can say where it ends.
    CHECK(t.context.workspace.selection() == rect(3, 10, 1, 3));
    CHECK_FALSE(t.grid.shownPicture().isBoxBeingDrawn);
}

TEST_CASE("a box that leaves the grid ends at its edge")
{
    BoxGrid t;
    t.finger.held = withShift;
    t.finger.press(t.at({{3, 10}, 0.9f, 0.9f}));
    t.finger.dragTo({-400, -400});
    CHECK(t.grid.shownPicture().selection == rect(0, 0, 4, 11));
    t.finger.dragTo({9000, 9000});
    CHECK(t.grid.shownPicture().selection == rect(4, 11, trackCount - 4, 21));
    t.finger.release();
    CHECK(t.context.workspace.selection() == rect(4, 11, trackCount - 4, 21));
}

TEST_CASE("only a selection box draws a box, and it goes away when the press is cancelled")
{
    BoxGrid t;
    t.put({2, 2}, note);
    t.finger.press(t.centreOf({2, 2}));
    t.finger.dragTo(t.centreOf({5, 9}));
    CHECK_FALSE(t.grid.shownPicture().isBoxBeingDrawn);
    t.finger.release();

    t.finger.held = withShift;
    t.finger.press(t.centreOf({3, 3}));
    t.finger.dragTo(t.centreOf({4, 4}));
    CHECK(t.grid.shownPicture().isBoxBeingDrawn);
    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK_FALSE(t.grid.shownPicture().isBoxBeingDrawn);
}

TEST_CASE("while a box is drawn, nothing shows where the pointer is between the selected slots and the next ones")
{
    constexpr SlotPosition underPointer{6, 6};
    for (const auto& way : waysToDraw()) {
        CAPTURE(way.name);
        DrawnGrid t{way};
        const auto insideSlot = t.grid.slotPlaces().slot(underPointer).reduced(grid::outlineReach);
        const auto untouched = t.imageOf(insideSlot);
        t.finger.press(t.at({boxStart}));
        for (const auto& [across, down] : {std::pair{0.6f, 0.4f}, std::pair{0.8f, 0.25f}}) {
            t.finger.dragTo(t.at({underPointer, across, down})); // Short of its middle.
            REQUIRE(t.grid.shownPicture().selection == rect(3, 7, 3, 4));
            CHECK(test::largestDifference(t.imageOf(insideSlot), untouched) == 0);
        }
    }
}

TEST_CASE("a selection box is white while it is drawn and green once the button is let go")
{
    const auto white = juce::Colours::white, green = look::colour::ribbitGreen;
    for (const auto& way : waysToDraw()) {
        CAPTURE(way.name);
        DrawnGrid t{way};
        const auto atFirst = t.image();
        const auto isTintedAt = [&](SlotPosition slot, juce::Colour tint) {
            const auto middle = t.centreOf(slot);
            return test::isTinted(t.colourAt(middle, atFirst), t.colourAt(middle, t.image()), tint);
        };
        const auto before = t.pixels();
        REQUIRE(before.green > 0);
        CHECK(before.red == 0);

        t.finger.press(t.at({boxStart}));
        CHECK(t.pixels().red == 0); // It may still be a click.
        for (const auto& to : {Spot{{3, 9}, 0.2f}, Spot{{5, 6}}, Spot{{1, 13}}}) {
            t.finger.dragTo(t.at(to));
            const auto now = t.pixels();
            CHECK(now.red == 0);
            CHECK(now.green == 0);
            CHECK(t.hasWholeEdge(white));
            CHECK(isTintedAt(to.slot, white));
        }

        t.finger.release();
        CHECK(t.context.workspace.selection() == rect(1, 10, 3, 4));
        const auto after = t.pixels();
        CHECK(after.red == 0);
        CHECK(after.green > 0);
        CHECK(t.hasWholeEdge(green));
        CHECK(isTintedAt({1, 13}, green));
    }
}

TEST_CASE("Escape while a box is drawn brings the old selection back in green")
{
    for (const auto& way : waysToDraw()) {
        CAPTURE(way.name);
        DrawnGrid t{way};
        const auto before = t.image();
        t.finger.press(t.at({boxStart}));
        t.finger.dragTo(t.at({{5, 6}}));
        CHECK(t.hasWholeEdge(juce::Colours::white));
        t.type(juce::KeyPress{juce::KeyPress::escapeKey});
        CHECK(test::largestDifference(t.image(), before) == 0);
        t.finger.release();
        CHECK(t.context.workspace.selection() == rect(6, 20, 2, 3));
        CHECK(test::largestDifference(t.image(), before) == 0);
    }
}

TEST_CASE("a copy is red while moving notes is not")
{
    struct Drag {
        std::string name;
        int held;
        SlotPosition to;
    };
    for (const auto& [name, held, to] : {Drag{"notes", Mods::leftButtonModifier, {5, 14}},
                                         Drag{"middle copy", Mods::middleButtonModifier, {3, 14}},
                                         Drag{"horizontal copy", Mods::rightButtonModifier, {3, 14}},
                                         Drag{"vertical copy", Mods::rightButtonModifier, {1, 10}}}) {
        CAPTURE(name);
        DrawnGrid t{{name, held, note}};
        t.context.workspace.select(SlotRect::single(boxStart));
        t.finger.press(t.at({boxStart}));
        t.finger.dragTo(t.at({to}));
        CHECK((t.pixels().red > 0) == (held != Mods::leftButtonModifier));
        t.finger.release();
    }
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

        t.finger.held = withShift;
        CHECK(t.drawBox(from, to) == rect(2, 4, 2, 2));
        t.context.workspace.copy();
        t.finger.held = Mods{Mods::leftButtonModifier};
        t.tap({5, 20});
        t.context.workspace.paste();

        expected.at({5, 20}) = low;
        expected.at({6, 21}) = high;
        expected.at({5, 21}) = expected.at({6, 20}) = Empty{}; // Gaps between the notes still count.
        CHECK(t.slots() == expected);
    }
}

namespace {
bool redAbove(test::TestGrid& t, SlotPosition slot)
{
    const auto bounds = t.grid.slotPlaces().slot(slot);
    const auto image = test::drawGrid(t.grid.shownPicture(), 2.0f);
    return image.getPixelAt(juce::roundToInt(bounds.getCentreX() * 2),
                            juce::roundToInt(bounds.getY() * 2) - 3) == look::colour::ribbitRed;
}
} // namespace

TEST_CASE("the note eraser follows one empty cell at a time")
{
    test::TestGrid t;
    t.pressRight({2, 5});
    t.finger.dragTo(t.centreOf({2, 7}));
    CHECK(redAbove(t, {2, 7}));
    CHECK_FALSE(redAbove(t, {2, 6}));
    const auto before = t.grid.shownPicture();
    auto image = test::drawGrid(before);
    t.finger.dragTo(t.centreOf({2, 8}));
    const auto& after = t.grid.shownPicture();
    test::redrawChanges(image, before, after);
    CHECK(test::largestDifference(image, test::drawGrid(after)) == 0);
    CHECK(redAbove(t, {2, 8}));
    CHECK_FALSE(redAbove(t, {2, 7}));
    t.finger.release();
    CHECK_FALSE(redAbove(t, {2, 8}));
}

TEST_CASE("a right drag inside a note box repeats whole widths from any column, including gaps")
{
    for (int grab = 0; grab < 4; ++grab) {
        CAPTURE(grab);
        test::TestGrid t;
        SlotGrid before;
        before.at({1, 4}) = Stop{};
        before.at({1, 0}) = note;
        before.at({2, 2}) = Stop{};
        before.at({1, 3}) = PatternBreak{};
        t.openPattern(before);
        t.selectBox({1, 0}, {2, 3});
        t.pressRight({1, grab});
        t.finger.dragTo(t.centreOf({2, 3}));
        CHECK(t.grid.shownPicture().slots == before);
        auto expected = before;
        for (int start : {4, 8, 12}) {
            for (int track : {1, 2})
                for (int step = 0; step < 4; ++step)
                    expected.at({track, start + step}) = before.at({track, step});
            if (grab == 2 && start < 12)
                continue;
            t.finger.dragTo(t.centreOf({4, start}));
            CHECK(redAbove(t, {1, 4}));
            CHECK(redAbove(t, {1, start + 3}));
            CHECK_FALSE(redAbove(t, {1, start + 4}));
            CHECK(t.grid.shownPicture().slots == expected);
            t.finger.dragTo(t.centreOf({1, start + 3}));
            CHECK(t.grid.shownPicture().slots == expected);
        }
        t.finger.dragTo(t.centreOf({1, grab}));
        CHECK(t.grid.shownPicture().slots == expected);
        CHECK(t.slots() == before);
        if (grab == 0)
            t.type(juce::KeyPress{juce::KeyPress::escapeKey});
        t.finger.release();
        if (grab != 0) {
            CHECK(t.slots() == expected);
            t.context.workspace.undo();
        }
        CHECK(t.slots() == before);
        CHECK_FALSE(t.context.editor.canUndo());
    }
}

TEST_CASE("a right drag outside a note box erases from the press with the box size")
{
    for (const bool gap : {false, true})
        for (const bool cancel : {false, true}) {
            test::TestGrid t;
            SlotGrid before;
            for (int track = 1; track <= 5; ++track)
                for (int step = 1; step <= 9; ++step)
                    before.at({track, step}) = note;
            if (gap)
                before.at({2, 5}) = Empty{};
            t.openPattern(before);
            t.selectBox({2, 2}, {3, 3});
            t.pressRight({2, 5});
            t.finger.dragTo(t.centreOf({2, 5}).translated(3, 0));
            CHECK(t.grid.shownPicture().slots == before);
            auto expected = before;
            t.finger.dragTo(t.centreOf({2, 5}).translated(6, 0));
            for (int track : {2, 3})
                for (int step : {5, 6})
                    expected.at({track, step}) = Empty{};
            CHECK(t.grid.shownPicture().slots == expected);
            t.finger.dragTo(t.centreOf({2, 7}));
            CHECK(redAbove(t, {2, 7}));
            CHECK(redAbove(t, {2, 8}));
            CHECK_FALSE(redAbove(t, {2, 6}));
            for (int track : {2, 3})
                for (int step : {7, 8})
                    expected.at({track, step}) = Empty{};
            CHECK(t.grid.shownPicture().slots == expected);
            t.finger.dragTo(t.centreOf({2, 3}));
            for (int track : {2, 3})
                for (int step : {3, 4})
                    expected.at({track, step}) = Empty{};
            CHECK(t.grid.shownPicture().slots == expected);
            CHECK(t.slots() == before);
            if (cancel)
                t.type(juce::KeyPress{juce::KeyPress::escapeKey});
            t.finger.release();
            if (!cancel) {
                CHECK(t.slots() == expected);
                t.context.workspace.undo();
            }
            CHECK(t.slots() == before);
            CHECK_FALSE(t.context.editor.canUndo());
        }
}

TEST_CASE("Shift clicks keep the original anchor on both sides of the grid")
{
    for (const auto side : {PatternSide::notes, PatternSide::automation}) {
        BoxGrid rig;
        rig.context.workspace.showSide(side);
        rig.tap({4, 8});
        rig.finger.held = withShift;
        for (const SlotPosition end : {SlotPosition{2, 3}, SlotPosition{6, 12}}) {
            rig.finger.press(rig.centreOf(end));
            rig.finger.release();
            CHECK(rig.context.workspace.selection() == SlotRect::spanning({4, 8}, end));
        }
    }
}

TEST_CASE("adding and toggling slots leaves gaps and anchors the next rectangle")
{
    constexpr int add = Mods::leftButtonModifier | Mods::commandModifier;
    for (const auto side : {PatternSide::notes, PatternSide::automation}) {
        BoxGrid rig;
        auto& workspace = rig.context.workspace;
        workspace.showSide(side);
        rig.tap({1, 2});
        rig.finger.held = Mods{add};
        rig.tap({4, 7});
        CHECK(workspace.selectedCells().contains(2, 1));
        CHECK_FALSE(workspace.selectedCells().contains(5, 2));
        CHECK(workspace.selectedCells().contains(7, 4));
        rig.finger.held = Mods{add | Mods::shiftModifier};
        rig.tap({6, 10});
        CHECK(workspace.selectedCells().contains(2, 1));
        CHECK(workspace.selectedCells().contains(8, 5));
        CHECK_FALSE(workspace.selectedCells().contains(5, 2));
        rig.finger.held = Mods{add};
        rig.tap({5, 8});
        CHECK_FALSE(workspace.selectedCells().contains(8, 5));
        CHECK(workspace.selectedCells().contains(9, 5));
        rig.finger.held = withShift;
        rig.tap({3, 6});
        CHECK(workspace.selection() == SlotRect::spanning({5, 8}, {3, 6}));
        CHECK_FALSE(workspace.selectedCells().contains(2, 1));
        rig.finger.held = Mods{add | Mods::shiftModifier};
        rig.finger.press(rig.at({{10, 15}, 0.1f}));
        rig.finger.dragTo(rig.at({{10, 18}, 0.4f}));
        rig.finger.release();
        CHECK(workspace.selectedCells().contains(6, 3));
        CHECK(workspace.selectedCells().contains(17, 10));
        CHECK_FALSE(workspace.selectedCells().contains(18, 10));
        CHECK_FALSE(workspace.selectedCells().contains(11, 7));
        rig.selectBox({1, 1}, {2, 2});
        CHECK_FALSE(workspace.selectedCells().contains(17, 10));
        CHECK_FALSE(rig.context.editor.canUndo());
    }
}

TEST_CASE("separate outlines follow the exposed slot edges on both sides")
{
    constexpr int add = Mods::leftButtonModifier | Mods::commandModifier;
    for (const auto side : {PatternSide::notes, PatternSide::automation}) {
        BoxGrid rig;
        rig.context.workspace.showSide(side);
        const auto edge = [&](SlotPosition slot) {
            const auto point = rig.centreOf(slot).withY(rig.grid.slotPlaces().slot(slot).getY() + 1);
            return DrawnGrid::colourAt(point, test::drawGrid(rig.grid.shownPicture(), DrawnGrid::scale));
        };
        rig.tap({1, 2});
        rig.finger.held = Mods{add};
        rig.tap({4, 7});
        rig.finger.held = Mods{add | Mods::shiftModifier};
        rig.tap({6, 10});
        CHECK(edge({1, 2}) == look::colour::active);
        CHECK(edge({4, 8}) == look::colour::active);
        CHECK(edge({5, 8}) != look::colour::active);
        CHECK(edge({3, 5}) != look::colour::active);
        rig.finger.held = Mods{add};
        rig.tap({5, 8});
        CHECK(edge({5, 8}) != look::colour::active);
        CHECK(edge({6, 8}) == look::colour::active);
        rig.finger.held = Mods{add | Mods::shiftModifier};
        rig.finger.press(rig.centreOf({9, 14}));
        rig.finger.dragTo(rig.centreOf({10, 17}));
        CHECK(edge({4, 8}) == look::colour::active);
        const auto preview = rig.grid.shownPicture();
        CHECK(preview.isBoxBeingDrawn);
        const auto top = rig.grid.slotPlaces().slot({9, 16}).getY() - grid::outlineReach / 2;
        const auto whiteEdge = rig.centreOf({9, 16}).withY(top);
        CHECK(DrawnGrid::colourAt(whiteEdge, test::drawGrid(preview, DrawnGrid::scale)) == juce::Colours::white);
        rig.finger.release();
        CHECK(edge({9, 16}) == look::colour::active);
        CHECK(edge({4, 8}) == look::colour::active);
        const auto confirmed = rig.grid.shownPicture();
        auto image = test::drawGrid(confirmed);
        rig.finger.held = Mods{Mods::leftButtonModifier};
        rig.tap({9, 14});
        const auto plain = rig.grid.shownPicture();
        test::redrawChanges(image, confirmed, plain, 1.0f);
        CHECK(test::largestDifference(image, test::drawGrid(plain)) == 0);
    }
}
