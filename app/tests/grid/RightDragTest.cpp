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
constexpr int right = Mods::rightButtonModifier, withShift = right | Mods::shiftModifier;

const std::vector<Slot>& fillings()
{
    static const std::vector<Slot> all{Slot{note}, Slot{Stop{}}, Slot{PatternBreak{}}};
    return all;
}

enum class Does { drawBox, erase, changePitch, makeNote, copy };

// The same direction, for whatever is in the slot. Only up and down make a difference.
Does whatItDoes(const Slot& filling, Does onNote)
{
    if (std::holds_alternative<Note>(filling) || onNote != Does::changePitch)
        return onNote;
    return std::holds_alternative<Stop>(filling) ? Does::makeNote : Does::copy;
}

// Counted from straight to the right, against the clock.
struct Direction {
    int degrees;
    Does onNote;
};
const std::vector<Direction> directions{{0, Does::erase},         {44, Does::erase},        {45, Does::erase},
                                        {46, Does::changePitch},  {90, Does::changePitch},  {134, Does::changePitch},
                                        {135, Does::drawBox},     {136, Does::drawBox},     {180, Does::drawBox},
                                        {225, Does::drawBox},     {226, Does::changePitch}, {270, Does::changePitch},
                                        {314, Does::changePitch}, {315, Does::erase}};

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
    void pressAndMove(juce::Point<float> way)
    {
        finger.press(start());
        finger.dragTo(start() + way);
    }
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

void checkRelease(RightDragGrid& t, Does expected, const SlotGrid& before, SlotPosition target)
{
    CHECK(t.grid.shownPicture().isBoxBeingDrawn == (expected == Does::drawBox));
    t.finger.release();
    CHECK_FALSE(t.grid.shownPicture().isBoxBeingDrawn);
    switch (expected) {
    case Does::drawBox:
        CHECK(t.slots() == before);
        CHECK(t.context.workspace.selection() == SlotRect::spanning(origin, target));
        break;
    case Does::erase: // The slots on its track up to where it has come, which is nowhere on the left.
        CHECK(t.slots() == (target.step > origin.step ? with(before, origin, Empty{}) : before));
        CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
        break;
    case Does::changePitch: {
        const auto pitch = std::get<Note>(t.slots().at(origin)).pitch;
        CHECK((pitch < note.pitch) == (target.track > origin.track));
        auto changed = note;
        changed.pitch = pitch;
        CHECK(pitch != note.pitch);
        CHECK(t.slots() == with(before, origin, changed));
        break;
    }
    case Does::makeNote: {
        const auto made = std::get<Note>(t.slots().at(origin));
        CHECK((made.pitch < Pitch{60}) == (target.track > origin.track));
        CHECK(made == t.context.workspace.nextNote(made.pitch));
        CHECK(t.slots() == with(before, origin, made));
        break;
    }
    case Does::copy:
        CHECK(t.slots() == with(before, target, before.at(origin)));
        break;
    }
}
} // namespace

TEST_CASE("the first movement of the right button decides what a drag from a filled slot does")
{
    for (const auto& filling : fillings())
        for (const auto& [degrees, onNote] : directions)
            for (const auto length : {4.0f, 5.0f})
                for (const auto target : {SlotPosition{5, 6}, SlotPosition{1, 14}}) { // Where it goes afterwards.
                    CAPTURE(filling.index());
                    CAPTURE(degrees);
                    CAPTURE(length);
                    CAPTURE(target.step);
                    RightDragGrid t{filling};
                    const auto before = t.slots();
                    t.pressAndMove(wayTo(degrees, length));
                    CHECK(t.slots() == before);
                    t.finger.dragTo(t.centreOf(target));
                    checkRelease(t, whatItDoes(filling, onNote), before, target);
                }
}

TEST_CASE("when only the release says where a right drag went, that decides")
{
    struct Case {
        SlotPosition target;
        Does onNote;
    };
    for (const auto& filling : fillings())
        for (const auto& [target, onNote] :
             {Case{{3, 6}, Does::drawBox}, Case{{5, 6}, Does::drawBox}, Case{{1, 6}, Does::drawBox},
              Case{{3, 14}, Does::erase}, Case{{5, 14}, Does::erase}, Case{{6, 9}, Does::changePitch}}) {
            CAPTURE(filling.index());
            CAPTURE(target.track);
            CAPTURE(target.step);
            RightDragGrid t{filling};
            const auto before = t.slots();
            t.finger.press(t.start());
            t.finger.releaseAt(t.centreOf(target));
            const auto does = whatItDoes(filling, onNote);
            if (does == Does::drawBox)
                CHECK(t.context.workspace.selection() == SlotRect::spanning(origin, target));
            else if (does == Does::copy)
                CHECK(t.slots().at(target) == filling);
            else if (does == Does::erase)
                CHECK(t.slots() == SlotGrid{});
            else
                CHECK(std::holds_alternative<Note>(t.slots().at(origin)));
            CHECK((t.slots() == before) == (does == Does::drawBox));
        }
}

TEST_CASE("a right click with a hand that shakes erases what is in the slot, in every direction and over its edge")
{
    for (const auto& filling : fillings())
        for (const auto& [degrees, onNote] : directions)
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
                CHECK(t.slots() == with(before, origin, Empty{}));
            }
}

TEST_CASE("a right click on a stop or a break may wander about inside the slot, and on a note it is a drag then")
{
    for (const auto& filling : fillings())
        for (const auto& [degrees, onNote] : directions) {
            CAPTURE(filling.index());
            CAPTURE(degrees);
            RightDragGrid t{filling};
            const auto before = t.slots();
            t.pressAndMove(wayTo(degrees, 7.0f)); // Less than a semitone.
            t.finger.release();
            const auto isNote = std::holds_alternative<Note>(filling);
            CHECK(t.slots() == (isNote ? before : with(before, origin, Empty{})));
            CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
        }
}

TEST_CASE("a right drag to the left draws the same box as a drag with Shift, wherever in the slot it begins")
{
    const std::vector<juce::Point<float>> starts{{0.2f, 0.5f}, {0.8f, 0.5f}, {0.5f, 0.2f}, {0.5f, 0.8f}};
    const std::vector<juce::Point<float>> spots{{0.1f, 0.1f}, {0.9f, 0.9f}};
    for (const auto& filling : fillings())
        for (const auto& start : starts)
            for (const auto target : {SlotPosition{3, 6}, SlotPosition{0, 7}, SlotPosition{6, 10}, SlotPosition{5, 13}})
                for (const auto& spot : spots) {
                    CAPTURE(filling.index());
                    CAPTURE(target.track);
                    CAPTURE(target.step);
                    const auto drawnWith = [&](int held) {
                        RightDragGrid t{filling};
                        const auto at = [&](SlotPosition slot, juce::Point<float> part) {
                            return t.grid.slotPlaces().slot(slot).getRelativePoint(part.x, part.y);
                        };
                        t.finger.held = Mods{held};
                        t.finger.press(at(origin, start));
                        t.finger.dragTo(at(origin, start) - juce::Point{5.0f, 0.0f});
                        t.finger.dragTo(at(target, spot));
                        const auto isBox = t.grid.shownPicture().isBoxBeingDrawn;
                        const auto lit = t.grid.shownPicture().selection;
                        t.finger.release();
                        CHECK(t.context.workspace.selection() == lit);
                        CHECK(lit.contains(origin));
                        CHECK(t.slots().at(origin) == filling);
                        return std::pair{isBox, lit};
                    };
                    const auto expected = drawnWith(Mods::leftButtonModifier | Mods::shiftModifier);
                    CHECK(expected.first);
                    CHECK(drawnWith(right) == expected);
                    CHECK(drawnWith(withShift) == expected);
                }
}

TEST_CASE("Escape ends a box that the right button draws, and the rest of the press does nothing")
{
    for (const auto& filling : fillings()) {
        CAPTURE(filling.index());
        RightDragGrid t{filling};
        t.selectBox({6, 20}, {7, 22});
        t.finger.held = Mods{right};
        const auto song = t.context.editor.snapshot();
        const auto selection = t.context.workspace.selection();
        t.pressAndMove({-5, 0});
        t.finger.dragTo(t.centreOf({4, 5}));
        REQUIRE(t.grid.shownPicture().isBoxBeingDrawn);
        t.type(juce::KeyPress{juce::KeyPress::escapeKey});
        CHECK_FALSE(t.grid.shownPicture().isBoxBeingDrawn);
        t.finger.dragTo(t.centreOf({4, 4}));
        t.finger.release();
        CHECK(t.context.editor.snapshot() == song);
        CHECK(t.context.workspace.selection() == selection);
    }
}

TEST_CASE("a right drag to the left from one of several selected notes draws a new box and changes no note")
{
    RightDragGrid t{note};
    t.put({3, 8}, note);
    t.selectBox({3, 8}, origin);
    t.finger.held = Mods{right};
    const auto song = t.context.editor.snapshot();
    t.pressAndMove({-5, 0});
    t.finger.dragTo(t.centreOf({4, 9}));
    CHECK_FALSE(t.isSounding());
    t.finger.release();
    CHECK(t.context.editor.snapshot() == song);
    CHECK(t.context.workspace.selection() == SlotRect::spanning({3, 9}, {4, 10}));
}

TEST_CASE("a right drag that begins to the right on a stop or a break draws and copies nothing when it turns back")
{
    for (const auto& filling : {Slot{Stop{}}, Slot{PatternBreak{}}}) {
        CAPTURE(filling.index());
        {
            RightDragGrid t{filling};
            const auto before = t.slots();
            const auto start = oneUnitInsideLeftEdge(t, origin);
            t.finger.press(start);
            t.finger.dragTo(start + juce::Point{5.0f, 0.0f});
            t.finger.dragTo(start - juce::Point{2.0f, 0.0f});
            t.finger.release();
            CHECK(t.slots() == before);
            CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
        }
        {
            RightDragGrid t{filling};
            const auto before = t.slots();
            const auto start = oneUnitInsideLeftEdge(t, origin);
            t.finger.press(start);
            t.finger.dragTo(start + juce::Point{5.0f, 0.0f});
            t.finger.dragTo(start - juce::Point{2.0f, 0.0f});
            t.finger.dragTo(start); // Where it was pressed, so this was a click.
            t.finger.release();
            CHECK(t.slots() == with(before, origin, Empty{}));
        }
    }
}

TEST_CASE("in the first step, a right click on a stop or a break erases it, also with a small shake into the labels")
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
            expected.at(firstStep) = Empty{};
            const auto start = oneUnitInsideLeftEdge(t, firstStep);
            t.finger.press(start);
            if (way != 0.0f)
                t.finger.dragTo(start + juce::Point{way, 0.0f});
            t.finger.release();
            CHECK(t.slots() == expected);
        }
    }
}

TEST_CASE("a right drag from the first step into the labels keeps a stop or a break and selects with the clamped slot")
{
    constexpr SlotPosition firstStep{3, 0};
    for (const auto& filling : {Slot{Stop{}}, Slot{PatternBreak{}}}) {
        CAPTURE(filling.index());
        {
            test::TestGrid t;
            t.put(firstStep, filling);
            t.finger.held = Mods{right};
            const auto before = t.slots();
            const auto start = oneUnitInsideLeftEdge(t, firstStep);
            t.finger.press(start);
            t.finger.dragTo(start - juce::Point{5.0f, 0.0f});
            t.finger.dragTo(start);
            t.finger.release();
            CHECK(t.slots() == before);
        }
        {
            test::TestGrid t;
            t.put(firstStep, filling);
            t.finger.held = Mods{right};
            const auto before = t.slots();
            const auto places = t.grid.slotPlaces();
            const auto start = oneUnitInsideLeftEdge(t, firstStep);
            const auto inAnotherRow = places.trackLabel(6).getCentre();
            t.finger.press(start);
            t.finger.dragTo(start - juce::Point{5.0f, 0.0f});
            t.finger.dragTo(inAnotherRow);
            const auto expected = SlotRect::spanning(firstStep, SlotPosition{6, 0});
            CHECK(t.grid.shownPicture().selection == expected);
            t.finger.release();
            CHECK(t.context.workspace.selection() == expected);
            CHECK(t.slots() == before);
        }
    }
}
