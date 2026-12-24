#include "TestGrid.h"

#include <doctest/doctest.h>

#include <string>

using namespace iconsequence;
using test::TestGrid;

namespace {
const Note low{.pitch = Pitch{48}, .velocity = Velocity{90}, .glide = true};
const Note high{.pitch = Pitch{72}};

// A block of 2 tracks by 3 steps in the middle, with notes at two corners and a stop. Move mode is on.
struct BlockToMove : TestGrid {
    static constexpr SlotRect block{.track = 3, .step = 12, .tracks = 2, .steps = 3};

    BlockToMove()
    {
        put({3, 12}, low);
        put({4, 13}, Stop{});
        put({4, 14}, high);
        drag({3, 12}, {4, 14});
        context.workspace.setMoveMode(true);
    }

    void checkBlockIsAt(const Pattern& pattern, int track, int step)
    {
        CHECK(pattern.at({track, step}) == Slot{low});
        CHECK(pattern.at({track + 1, step + 1}) == Slot{Stop{}});
        CHECK(pattern.at({track + 1, step + 2}) == Slot{high});
        CHECK(copySlots(pattern, SlotRect::wholePattern()).slots.size() - emptySlots(pattern) == 3);
    }

    static size_t emptySlots(const Pattern& pattern)
    {
        return static_cast<size_t>(
            std::ranges::count(copySlots(pattern, SlotRect::wholePattern()).slots, Slot{Empty{}}));
    }
};

SlotRect blockAt(int track, int step)
{
    return {.track = track, .step = step, .tracks = 2, .steps = 3};
}
} // namespace

TEST_CASE("a dragged block shows where it will land, and only lands when let go")
{
    BlockToMove t;
    t.finger.press(t.centreOf({4, 13}));
    t.finger.dragTo(t.centreOf({2, 20}));

    CHECK(t.grid.shownPicture().selection == blockAt(1, 19));
    CHECK(t.grid.shownPicture().liftedFrom == BlockToMove::block);
    t.checkBlockIsAt(t.grid.shownPicture().pattern, 1, 19);
    t.checkBlockIsAt(t.pattern(), 3, 12);

    t.finger.release();
    CHECK(t.context.workspace.selection() == blockAt(1, 19));
    CHECK(t.context.workspace.cursor() == SlotPosition{1, 19});
    CHECK_FALSE(t.grid.shownPicture().liftedFrom.has_value());
    t.checkBlockIsAt(t.pattern(), 1, 19);

    t.context.workspace.undo();
    t.checkBlockIsAt(t.pattern(), 3, 12);
}

TEST_CASE("a dragged block stops at every edge, so nothing is lost")
{
    struct Case {
        std::string direction;
        juce::Point<float> to;
        int track, step;
    };
    const auto middle = TestGrid{}.centreOf({3, 12});
    for (const auto& [direction, to, track, step] :
         {Case{"left", {-900, middle.y}, 3, 0}, Case{"right", {9000, middle.y}, 3, 29},
          Case{"up", {middle.x, -900}, 0, 12}, Case{"down", {middle.x, 9000}, 6, 12},
          Case{"top left", {-900, -900}, 0, 0}, Case{"bottom right", {9000, 9000}, 6, 29}}) {
        CAPTURE(direction);
        BlockToMove t;
        t.finger.press(t.centreOf({3, 12}));
        t.finger.dragTo(to);
        CHECK(t.grid.shownPicture().selection == blockAt(track, step));
        t.checkBlockIsAt(t.grid.shownPicture().pattern, track, step);
        t.finger.release();
        CHECK(t.context.workspace.selection() == blockAt(track, step));
        t.checkBlockIsAt(t.pattern(), track, step);
    }
}

TEST_CASE("a block slides along an edge it is touching")
{
    BlockToMove t;
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo({9000, t.centreOf({3, 12}).y});
    t.finger.dragTo({9000, t.centreOf({6, 12}).y});
    CHECK(t.grid.shownPicture().selection == blockAt(6, 29));
}

TEST_CASE("dragging from outside the selection moves the touched slot instead")
{
    BlockToMove t;
    t.put({0, 0}, high);
    t.drag({0, 0}, {0, 5});
    CHECK(t.context.workspace.selection() == SlotRect::single({0, 5}));
    CHECK(t.pattern().at({0, 0}) == Slot{Empty{}});
    CHECK(t.pattern().at({0, 5}) == Slot{high});
    CHECK(t.pattern().at({3, 12}) == Slot{low});
}

TEST_CASE("a moved block replaces notes, and its gaps erase nothing")
{
    BlockToMove t;
    const Note underNote{.pitch = Pitch{50}}, underGap{.pitch = Pitch{52}}, onTheWay{.pitch = Pitch{53}};
    t.put({3, 22}, underNote);
    t.put({3, 23}, underGap);
    t.put({3, 17}, onTheWay);
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo(t.centreOf({3, 17}));
    t.finger.dragTo(t.centreOf({3, 22}));
    t.finger.release();
    CHECK(t.pattern().at({3, 22}) == Slot{low});
    CHECK(t.pattern().at({3, 23}) == Slot{underGap});
    CHECK(t.pattern().at({3, 17}) == Slot{onTheWay});
}

TEST_CASE("escape puts a dragged block back")
{
    BlockToMove t;
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo(t.centreOf({0, 0}));
    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK(t.grid.shownPicture().selection == BlockToMove::block);
    t.finger.dragTo(t.centreOf({0, 1}));
    t.finger.release();
    CHECK(t.context.workspace.selection() == BlockToMove::block);
    t.checkBlockIsAt(t.pattern(), 3, 12);
}

TEST_CASE("a tap on the selection in move mode changes nothing")
{
    BlockToMove t;
    t.tap({4, 13});
    CHECK(t.context.workspace.selection() == BlockToMove::block);
    t.checkBlockIsAt(t.pattern(), 3, 12);
}

TEST_CASE("a block lands in the pattern it came from when playback moves on during the drag")
{
    BlockToMove t;
    const auto first = t.context.workspace.shownPatternId(), second = t.addPattern();

    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo(t.centreOf({3, 13}));
    t.playUntilHeard(second);
    CHECK(t.context.workspace.shownPatternId() == first);
    t.finger.dragTo(t.centreOf({3, 15}));
    t.finger.release();

    t.checkBlockIsAt(*t.context.editor.song().findPattern(first), 3, 15);
    CHECK(t.context.workspace.shownPatternId() == second);
    CHECK(t.grid.shownPicture().pattern.id == second);
}

TEST_CASE("a block lands where it is let go, also when only the release says where")
{
    BlockToMove t;
    t.finger.press(t.centreOf({3, 12}));
    t.finger.dragTo(t.centreOf({3, 14}));
    t.finger.releaseAt(t.centreOf({5, 16}));
    CHECK(t.context.workspace.selection() == blockAt(5, 16));
    t.checkBlockIsAt(t.pattern(), 5, 16);

    t.finger.press(t.centreOf({5, 16}));
    t.finger.releaseAt(t.centreOf({3, 12}));
    t.checkBlockIsAt(t.pattern(), 3, 12);
}

TEST_CASE("a key that changes the selection ends the drag, and nothing moves")
{
    const auto command = juce::ModifierKeys::commandModifier;
    for (const auto& key : {juce::KeyPress{juce::KeyPress::downKey}, juce::KeyPress{juce::KeyPress::rightKey},
                            juce::KeyPress{'a', command, 0}}) {
        CAPTURE(key.getTextDescription());
        BlockToMove t;
        t.finger.press(t.centreOf({3, 12}));
        t.finger.dragTo(t.centreOf({3, 14}));
        t.type(key);
        const auto selection = t.context.workspace.selection();
        CHECK(selection != BlockToMove::block);
        CHECK_FALSE(t.grid.shownPicture().liftedFrom.has_value());

        t.finger.dragTo(t.centreOf({3, 16}));
        t.finger.release();
        CHECK(t.context.workspace.selection() == selection);
        CHECK(t.grid.shownPicture().selection == selection);
        t.checkBlockIsAt(t.pattern(), 3, 12);
    }
}
