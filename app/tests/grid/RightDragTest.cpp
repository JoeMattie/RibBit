#include "TestGrid.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}, .velocity = Velocity{90}, .glide = true};
constexpr SlotPosition origin{3, 10};
constexpr int right = Mods::rightButtonModifier;

const std::vector<Slot>& fillings()
{
    static const std::vector<Slot> all{Slot{note}, Slot{Stop{}}, Slot{PatternBreak{}}};
    return all;
}

// The longer one of its two sides has this length.
juce::Point<float> wayTo(int degrees, float length)
{
    const auto angle = juce::degreesToRadians(static_cast<double>(degrees));
    const auto x = std::cos(angle), y = -std::sin(angle);
    const auto scale = static_cast<double>(length) / std::max(std::abs(x), std::abs(y));
    const auto isDiagonal = degrees % 90 == 45; // Both sides are exactly the same then.
    const auto side = [&](double part) {
        return isDiagonal ? std::copysign(length, static_cast<float>(part)) : static_cast<float>(part * scale);
    };
    return {side(x), side(y)};
}

struct RightDragGrid : test::TestGrid {
    explicit RightDragGrid(const Slot& filling)
    {
        put(origin, filling);
        finger.held = Mods{right};
    }

    // Whole numbers, so that the way from there has exactly the length that a test asks for.
    juce::Point<float> start() const { return centreOf(origin).roundToInt().toFloat(); }
};

SlotGrid with(SlotGrid slots, SlotPosition slot, const Slot& contents)
{
    slots.at(slot) = contents;
    return slots;
}

juce::Point<float> oneUnitInsideLeftEdge(const test::TestGrid& t, SlotPosition slot)
{
    const auto rect = t.grid.slotPlaces().slot(slot);
    return {rect.getX() + 1.0f, rect.getCentreY()};
}

} // namespace

TEST_CASE("a small shake in any direction still right-clicks the pressed slot, even across its edge")
{
    for (const auto& filling : fillings())
        for (const auto degrees : {0, 45, 90, 135, 180, 225, 270, 315})
            for (const auto isAtCorner : {false, true}) {
                CAPTURE(filling.index());
                CAPTURE(degrees);
                CAPTURE(isAtCorner);
                RightDragGrid t{filling};
                const auto before = t.slots();
                const auto slot = t.grid.slotPlaces().slot(origin);
                const auto start = isAtCorner ? slot.getTopLeft() + juce::Point{0.5f, 0.5f} : t.start();
                t.finger.press(start);
                t.finger.dragTo(start + wayTo(degrees, 3.0f));
                CHECK(t.grid.shownPicture().slots == before);
                t.finger.release();
                if (std::holds_alternative<Note>(filling))
                    CHECK(t.slots() == with(before, origin, Empty{}));
                else
                    CHECK(t.slots() == with(before, {0, 0}, filling));
            }
}

TEST_CASE("in the first step, a right click on a stop or a break copies it back, also with a small shake into the labels")
{
    constexpr SlotPosition firstStep{3, 0};
    for (const auto& filling : {Slot{Stop{}}, Slot{PatternBreak{}}}) {
        CAPTURE(filling.index());
        for (const auto way : {0.0f, -3.0f}) {
            CAPTURE(way);
            test::TestGrid t;
            t.put(firstStep, filling);
            t.finger.held = Mods{right};
            auto expected = t.slots();
            expected.at({0, 0}) = filling;
            const auto start = oneUnitInsideLeftEdge(t, firstStep);
            t.finger.press(start);
            if (way != 0.0f)
                t.finger.dragTo(start + juce::Point{way, 0.0f});
            t.finger.release();
            CHECK(t.slots() == expected);
        }
    }
}

TEST_CASE("right drag overwrites only the destination in every direction")
{
    for (const auto& source : {Slot{note}, Slot{Stop{}}, Slot{PatternBreak{}}})
        for (const auto target : {SlotPosition{3, 4}, {3, 14}, {0, 10}, {6, 10}, {6, 15}}) {
            RightDragGrid t{source};
            t.put(target, Note{.pitch = Pitch{48}});
            t.put({3, 11}, Stop{});
            const auto before = t.slots();
            t.finger.press(t.start());
            CHECK(t.slots() == before);
            t.finger.dragTo(t.centreOf(target));
            CHECK(t.slots() == before);
            t.finger.release();
            CHECK(t.slots() == with(before, target, source));
            t.context.workspace.undo();
            CHECK(t.slots() == before);
        }
}

TEST_CASE("a right drag sweeps a selected pair even when only the release gives the destination")
{
    RightDragGrid t{note};
    t.put({3, 11}, Stop{});
    t.put({1, 6}, Stop{});
    t.context.workspace.select(SlotRect::spanning(origin, {3, 11}));
    auto expected = t.slots();
    expected.at(origin) = Empty{};
    expected.at({3, 11}) = Empty{};
    expected.at({1, 6}) = Empty{};
    t.finger.press(t.start());
    t.finger.releaseAt(t.centreOf({1, 5}));
    CHECK(t.slots() == expected);
}

TEST_CASE("Delete before a right drag leaves the destination note alone")
{
    constexpr SlotPosition target{3, 14};
    RightDragGrid t{note};
    t.put(target, Note{.pitch = Pitch{48}, .offset = NoteOffset{12}});
    t.context.workspace.select(SlotRect::single(origin));
    const auto before = t.slots();
    const auto deleted = with(before, origin, Empty{});

    t.finger.press(t.start());
    t.type(juce::KeyPress{juce::KeyPress::deleteKey});
    REQUIRE(t.slots() == deleted);
    t.finger.dragTo(t.centreOf(target));
    CHECK(t.grid.shownPicture().slots == deleted);
    t.finger.release();
    CHECK(t.slots() == deleted);
    t.context.workspace.undo();
    CHECK(t.slots() == before);
}
