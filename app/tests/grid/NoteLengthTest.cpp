#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}};
constexpr SlotPosition start{2, 6};

int lengthIn(const Pattern& pattern)
{
    REQUIRE(pattern.at(start) == Slot{note});
    int length = 1;
    while (start.step + length < stepCount &&
           std::holds_alternative<Hold>(pattern.at({start.track, start.step + length})))
        ++length;
    return length;
}

// A note of 4 steps.
struct GridWithTail : test::TestGrid {
    GridWithTail()
    {
        put(start, note);
        for (int step = 1; step < 4; ++step)
            put({start.track, start.step + step}, Hold{});
    }
    int length() const { return lengthIn(pattern()); }
    int shownLength() const { return lengthIn(grid.shownPicture().pattern); }
};
} // namespace

TEST_CASE("the second press shows no change, and letting go without moving leaves one step")
{
    GridWithTail t;
    t.pressTwice(start);
    t.finger.dragTo(t.centreOf(start) + juce::Point{3.0f, -3.0f}); // A hand is never quite still.
    CHECK(t.shownLength() == 4);
    CHECK(t.length() == 4);

    t.finger.release();
    CHECK(t.length() == 1);
    CHECK(t.context.workspace.cursor() == start);
    CHECK(t.context.workspace.selection() == SlotRect::single(start));
    t.context.workspace.undo();
    CHECK(t.length() == 4);
}

TEST_CASE("after the second press, a movement sideways makes the note reach to the step under the pointer")
{
    GridWithTail t;
    const auto before = t.pattern();
    t.pressTwice(start);
    t.finger.dragTo(t.centreOf(start) + juce::Point{5.0f, 2.0f}); // Decides, although it is still the same step.
    CHECK(t.shownLength() == 1);
    struct Stage {
        juce::Point<float> to;
        int length;
    };
    for (const auto& [to, length] :
         {Stage{t.centreOf({2, 11}), 6}, Stage{t.centreOf({2, 8}), 3}, Stage{t.centreOf({7, 10}), 5}, // Any row.
          Stage{t.centreOf({2, 0}), 1}, Stage{{9000, -400}, 26}, Stage{t.centreOf(start), 1},
          Stage{t.centreOf({0, 12}), 7}}) {
        t.finger.dragTo(to);
        CHECK(t.shownLength() == length);
        CHECK(t.pattern() == before); // The song waits for the release.
    }
    t.finger.releaseAt(t.centreOf({2, 13})); // The release alone can say where it ends.
    CHECK(t.length() == 8);
    CHECK(t.context.workspace.selection() == SlotRect::single(start));

    t.context.workspace.undo(); // From the second press to the release is one step.
    CHECK(t.pattern() == before);
}

TEST_CASE("a tail stops before the next note, before a break on any track, and at the edge")
{
    struct Case {
        std::string what;
        SlotPosition where;
        Slot slot;
        int length;
    };
    for (const auto& [what, where, slot, length] :
         {Case{"a note", {2, 13}, note, 7}, Case{"a break", {2, 14}, PatternBreak{}, 8},
          Case{"a break on another track", {7, 15}, PatternBreak{}, 9},
          Case{"a note on another track", {3, 13}, note, 26},
          Case{"a break before the note", {5, 2}, PatternBreak{}, 26},
          Case{"a mark without a note", {2, 20}, Hold{}, 26}}) {
        CAPTURE(what);
        GridWithTail t;
        t.put(where, slot);
        t.pressTwice(start);
        t.finger.dragTo({9000, 100});
        CHECK(t.shownLength() == length);
        t.finger.release();
        CHECK(t.length() == length);
        CHECK(t.pattern().at(where) == slot);
    }
}

TEST_CASE("only a plain press on the same note, right after a click on it, sets the length")
{
    struct Case {
        std::string what;
        std::function<void(GridWithTail&)> pressIt;
        bool setsLength;
    };
    const auto pressHolding = [](int modifiers) {
        return [modifiers](GridWithTail& t) {
            t.tap(start);
            t.finger.held = Mods{modifiers};
            t.finger.press(t.centreOf(start), 200);
        };
    };
    const auto doubleClickTime = juce::MouseEvent::getDoubleClickTimeout();
    const std::vector<Case> cases{
        {"right away", [](auto& t) { t.pressTwice(start); }, true},
        {"elsewhere on the same note",
         [](auto& t) {
             t.tap(start);
             t.finger.press(t.centreOf(start) + juce::Point{15.0f, -15.0f}, 200);
         },
         true},
        {"just in time",
         [=](auto& t) {
             t.tap(start);
             t.finger.press(t.centreOf(start), doubleClickTime);
         },
         true},
        {"for the third time",
         [](auto& t) {
             t.pressTwice(start);
             t.finger.release();
             t.context.workspace.undo();
             t.finger.press(t.centreOf(start), 200);
         },
         true},
        {"without a click", [](auto& t) { t.finger.press(t.centreOf(start)); }, false},
        {"too late",
         [=](auto& t) {
             t.tap(start);
             t.finger.press(t.centreOf(start), doubleClickTime + 1);
         },
         false},
        {"after a click on another slot",
         [](auto& t) {
             t.tap({2, 7});
             t.finger.press(t.centreOf(start), 200);
         },
         false},
        {"after a click on the note and one on another slot",
         [](auto& t) {
             t.tap(start);
             t.finger.press(t.centreOf({5, 5}), 100);
             t.finger.release();
             t.finger.press(t.centreOf(start), 100);
         },
         false},
        {"after a drag that came back",
         [](auto& t) {
             t.finger.press(t.centreOf(start));
             t.finger.dragTo(t.centreOf({4, 9}));
             t.finger.releaseAt(t.centreOf(start));
             t.finger.press(t.centreOf(start), 200);
         },
         false},
        {"after a press that was cancelled",
         [](auto& t) {
             t.finger.press(t.centreOf(start));
             t.type(KeyPress{KeyPress::escapeKey});
             t.finger.release();
             t.finger.press(t.centreOf(start), 200);
         },
         false},
        {"with Shift", pressHolding(Mods::leftButtonModifier | Mods::shiftModifier), false},
        {"with Ctrl", pressHolding(Mods::leftButtonModifier | Mods::ctrlModifier), false},
        {"with Option", pressHolding(Mods::leftButtonModifier | Mods::altModifier), false},
        {"with the right button", pressHolding(Mods::rightButtonModifier), false},
    };
    for (const auto& [what, pressIt, setsLength] : cases) {
        CAPTURE(what);
        GridWithTail t;
        pressIt(t);
        t.finger.dragTo(t.centreOf({2, 11}));
        CHECK((t.grid.shownPicture().pattern.at({2, 11}) == Slot{Hold{}}) == setsLength);
    }
}

TEST_CASE("a press and drag without the click before it still moves the note at once")
{
    GridWithTail t;
    t.drag(start, {5, 12});
    CHECK(t.pattern().at({5, 12}) == Slot{note});
    CHECK(t.pattern().at(start) == Slot{Empty{}});
}

TEST_CASE("the second press counts only in the pattern of the first")
{
    GridWithTail t;
    const auto first = t.context.workspace.shownPatternId(), second = t.addPattern();
    t.context.workspace.showPattern(second, 1);
    t.put(start, note);
    t.put({start.track, start.step + 1}, Hold{});
    t.context.workspace.showPattern(first, 0);

    t.finger.press(t.centreOf(start));
    t.playUntilHeard(second);
    t.finger.release(); // Now the grid catches up with the song.
    REQUIRE(t.context.workspace.shownPatternId() == second);
    t.finger.press(t.centreOf(start), 200);
    t.finger.dragTo(t.centreOf({5, 9}));
    CHECK(t.grid.shownPicture().pattern.at({5, 9}) == Slot{note}); // So it moves.
}

TEST_CASE("a quick click on a note that was just pasted leaves it as it is")
{
    GridWithTail t;
    constexpr SlotPosition target{6, 20};
    auto& workspace = t.context.workspace;
    workspace.select(SlotRect::spanning(start, {start.track, start.step + 2}));
    workspace.copy();
    t.finger.press(t.centreOf(target)); // On the empty slot, to say where to paste.
    t.finger.release();
    workspace.paste();
    const auto pasted = t.pattern();
    REQUIRE(pasted.at(target) == Slot{note});

    t.finger.press(t.centreOf(target), 200);
    SUBCASE("a click changes nothing")
    {
        t.finger.release();
        CHECK(t.pattern() == pasted);
    }
    SUBCASE("a drag moves the note")
    {
        t.finger.dragTo(t.centreOf({7, 25}));
        t.finger.release();
        CHECK(t.pattern().at({7, 25}) == Slot{note});
    }
}

TEST_CASE("escape and a change of pattern bring the old tail back")
{
    const std::vector<std::function<void(GridWithTail&)>> ends{
        [](auto& t) { t.type(KeyPress{KeyPress::escapeKey}); },
        [](auto& t) {
            const auto shown = t.context.workspace.shownPatternId();
            t.context.workspace.showPattern(t.addPattern(), std::nullopt);
            t.context.workspace.showPattern(shown, 0);
        }};
    for (const auto& end : ends)
        for (const auto isDragged : {false, true}) {
            GridWithTail t;
            t.pressTwice(start);
            if (isDragged)
                t.finger.dragTo(t.centreOf({2, 15}));
            end(t);
            CHECK(t.shownLength() == 4);
            t.finger.release();
            CHECK(t.length() == 4);
        }
}

TEST_CASE("keys wait from the second press on, because it changes the note even without a drag")
{
    GridWithTail t;
    t.pressTwice(start);
    t.type(KeyPress{KeyPress::deleteKey});
    t.type(KeyPress{KeyPress::rightKey});
    t.finger.dragTo(t.centreOf({2, 7}));
    t.finger.release();
    CHECK(t.length() == 2);
}

TEST_CASE("the note sounds at the second press too, until a movement sideways sets its length")
{
    GridWithTail t;
    t.pressTwice(start);
    CHECK(t.isSounding());
    t.finger.dragTo(t.centreOf(start) + juce::Point{5.0f, 0.0f});
    CHECK_FALSE(t.isSounding());
    t.finger.release();
}

TEST_CASE("setting the same length again adds nothing to undo")
{
    GridWithTail t;
    t.pressTwice(start);
    t.finger.dragTo(t.centreOf({2, 9}));
    t.finger.release();
    CHECK(t.length() == 4);
    t.context.workspace.undo(); // So this takes back the last mark that was put there before.
    CHECK(t.length() == 3);
}

TEST_CASE("whatever is dragged, the grid shows before the release what the release does")
{
    test::TestGrid t;
    juce::Random dice{1};
    const auto anySlot = [&] { return SlotPosition{dice.nextInt(trackCount), dice.nextInt(stepCount)}; };
    for (int round = 0; round < 400; ++round) {
        auto song = t.context.editor.song();
        for (auto& track : song.patterns.front().slots)
            for (auto& slot : track) {
                const auto kind = dice.nextInt(100);
                slot = kind < 40   ? Slot{Empty{}}
                       : kind < 68 ? Slot{Note{.pitch = Pitch{40 + dice.nextInt(40)}}}
                       : kind < 99 ? Slot{Hold{}}
                                   : Slot{PatternBreak{}};
            }
        REQUIRE(t.context.editor.open(song).ok());
        t.settle();
        t.context.workspace.setDragAction(dice.nextBool() ? DragAction::move : DragAction::copy);
        t.context.workspace.select(SlotRect::spanning(anySlot(), anySlot()));

        const auto from = anySlot();
        const auto isSecondPress = dice.nextBool();
        if (isSecondPress)
            t.tap(from);
        t.finger.press(t.centreOf(from), 200);
        auto hasMoved = false;
        const auto dragTo = [&](juce::Point<float> point) {
            hasMoved = hasMoved || point != t.centreOf(from);
            t.finger.dragTo(point);
        };
        if (dice.nextBool()) // Up or down first, for the pitch.
            dragTo(t.centreOf(from) + juce::Point{0.0f, dice.nextBool() ? 20.0f : -20.0f});
        for (int moves = dice.nextInt(4); moves > 0; --moves)
            dragTo(t.centreOf(anySlot()));
        const auto shown = t.grid.shownPicture();
        t.finger.release();
        CAPTURE(round);
        if (hasMoved || !isSecondPress) // Without a movement, only the release of a second press takes the tail off.
            CHECK(t.pattern() == shown.pattern);
    }
}
