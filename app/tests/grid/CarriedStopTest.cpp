#include "HiddenWindow.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;

namespace {
const Note note{.pitch = Pitch{60}, .velocity = Velocity{90}, .glide = true};
constexpr SlotPosition origin{3, 6};

struct GridWithNote : test::TestGrid {
    GridWithNote()
    {
        put(origin, note);
        tap(origin);
    }
    bool looksLike(const grid::GridPicture& picture) const
    {
        return grid::changedAreas(grid.slotPlaces(), picture, grid.shownPicture()).isEmpty();
    }

    // The second press, and a movement that decides for the stop before it leaves the slot.
    void takeStop()
    {
        pressTwice(origin);
        finger.dragTo(centreOf(origin) + juce::Point{5.0f, 2.0f});
    }
    void carryStopTo(SlotPosition slot)
    {
        takeStop();
        finger.dragTo(centreOf(slot));
    }
};

Pattern withStopAt(Pattern pattern, SlotPosition slot)
{
    pattern.at(slot) = Stop{};
    return pattern;
}
} // namespace

TEST_CASE("after the second press, a movement sideways carries a stop, which lands on any slot and is one undo step")
{
    for (const auto action : {DragAction::move, DragAction::copy}) // That button is about notes.
        for (const auto target :
             {SlotPosition{3, 7}, SlotPosition{3, 31}, SlotPosition{3, 0}, SlotPosition{7, 9}, SlotPosition{0, 6}}) {
            GridWithNote t;
            t.context.workspace.setDragAction(action);
            const auto before = t.pattern();
            t.carryStopTo(target);
            CHECK(t.pattern() == before); // The song waits for the release.
            t.finger.release();
            CHECK(t.pattern() == withStopAt(before, target)); // So the note is as it was.
            CHECK(t.context.workspace.selection() == SlotRect::single(target));
            t.context.workspace.undo();
            CHECK(t.pattern() == before);
        }
}

TEST_CASE("a click on another control between the two presses ends the pair, so the drag copies the note")
{
    test::TestGrid t;
    t.put(origin, note);
    juce::Component board;
    juce::TextButton copyButton{"Move"};
    copyButton.onClick = [&] { t.context.workspace.setDragAction(DragAction::copy); };
    board.setSize(t.grid.getWidth() + 100, t.grid.getHeight());
    board.addAndMakeVisible(t.grid);
    board.addAndMakeVisible(copyButton);
    t.grid.setBounds(0, 0, t.grid.getWidth(), t.grid.getHeight());
    copyButton.setBounds(t.grid.getWidth() + 10, 10, 80, 30);
    test::HiddenWindow window{board};

    constexpr juce::int64 start = 1'000'000;
    constexpr SlotPosition target{origin.track, origin.step + 2};
    window.clickAt(t.grid, t.centreOf(origin), start);
    window.clickAt(copyButton, copyButton.getLocalBounds().getCentre().toFloat(), start + 100);
    CHECK(t.context.workspace.dragAction() == DragAction::copy);
    window.pressAt(t.grid, t.centreOf(origin), start + 200);
    window.dragTo(t.grid, t.centreOf(target), start + 220);
    window.releaseAt(t.grid, t.centreOf(target), start + 240);

    CHECK(t.pattern().at(origin) == Slot{note});
    CHECK(t.pattern().at(target) == Slot{note});
}

TEST_CASE("dropping a stop on a softer note leaves the loudness of the next note alone")
{
    GridWithNote t;
    constexpr SlotPosition target{5, 12};
    t.put(target, Note{.pitch = Pitch{72}, .velocity = Velocity{20}});
    t.carryStopTo(target);
    t.finger.release();
    CHECK(t.pattern().at(target) == Slot{Stop{}});
    CHECK(t.context.workspace.selection() == SlotRect::single(target));
    CHECK(t.context.workspace.velocity() == Velocity{90});

    constexpr SlotPosition empty{6, 20};
    t.tap(empty);
    t.context.workspace.enterNote(Pitch{60});
    CHECK(std::get<Note>(t.pattern().at(empty)).velocity == Velocity{90});
}

TEST_CASE("the slot under the pointer shows where the stop will land")
{
    GridWithNote t;
    const auto before = t.grid.shownPicture();
    t.takeStop();
    CHECK(t.looksLike(before));
    for (const auto slot : {SlotPosition{3, 7}, SlotPosition{5, 20}, SlotPosition{0, 6}}) {
        t.finger.dragTo(t.centreOf(slot));
        CHECK(t.grid.shownPicture().pattern == withStopAt(before.pattern, slot));
        CHECK(t.grid.shownPicture().selection == SlotRect::single(slot));
    }
    t.finger.dragTo(t.centreOf(origin));
    CHECK(t.looksLike(before));
    t.finger.dragTo({9000, 100});
    CHECK(t.looksLike(before));
}

TEST_CASE("a stop can be dropped where only the release says it is")
{
    GridWithNote t;
    const auto before = t.pattern();
    t.pressTwice(origin);
    t.finger.releaseAt(t.centreOf({4, 9}));
    CHECK(t.pattern() == withStopAt(before, {4, 9}));
}

TEST_CASE("the first movement decides between the pitch and a stop")
{
    GridWithNote t;
    const auto before = t.pattern();
    t.takeStop();
    t.finger.dragTo(t.centreOf(origin) - juce::Point{0.0f, 17.0f});
    CHECK(t.grid.shownPicture().pattern == before); // No other pitch.
    t.finger.dragTo(t.centreOf({1, origin.step}));
    t.finger.release();
    CHECK(t.pattern() == withStopAt(before, {1, origin.step}));

    t.context.workspace.undo();
    t.pressTwice(origin);
    t.finger.dragTo(t.centreOf(origin) - juce::Point{2.0f, 17.0f});
    t.finger.dragTo(t.centreOf({origin.track, 12}) - juce::Point{0.0f, 17.0f});
    t.finger.release();
    CHECK(t.pattern().at({origin.track, 12}) == Slot{Empty{}}); // No stop.
    CHECK(std::get<Note>(t.pattern().at(origin)).pitch == Pitch{62});
}

TEST_CASE("a dropped stop replaces a note or a break, and on another stop it changes nothing")
{
    constexpr SlotPosition target{5, 12};
    for (const auto& there : {Slot{Note{.pitch = Pitch{72}}}, Slot{PatternBreak{}}, Slot{Stop{}}}) {
        GridWithNote t;
        t.put(target, there);
        const auto before = t.pattern();
        const auto song = t.context.editor.snapshot();
        t.carryStopTo(target);
        t.finger.release();
        CHECK(t.pattern() == withStopAt(before, target));
        if (there == Slot{Stop{}}) {
            CHECK(t.context.editor.snapshot() == song);
            continue;
        }
        t.context.workspace.undo();
        CHECK(t.pattern() == before);
    }
}

TEST_CASE("Escape, and letting go outside the grid or on the slot of the note, change nothing")
{
    using End = std::function<void(GridWithNote&)>;
    const auto letGoAt = [](auto findPoint) { return End{[=](GridWithNote& t) { t.finger.releaseAt(findPoint(t)); }}; };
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
        GridWithNote t;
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

TEST_CASE("the note is let go when it gives a stop, and dropping the stop is silent")
{
    GridWithNote t;
    t.pressTwice(origin);
    CHECK(t.isSounding());
    t.finger.dragTo(t.centreOf(origin) + juce::Point{5.0f, 0.0f});
    CHECK_FALSE(t.isSounding());
    t.finger.dragTo(t.centreOf({3, 9}));
    t.finger.release();
    CHECK_FALSE(t.isSounding());
}

TEST_CASE("while playing, a carried stop lands in the pattern where it was taken, even if the song has moved on since")
{
    GridWithNote t;
    const auto first = t.context.workspace.shownPatternId(), second = t.addPattern();
    const auto patternNow = [&](PatternId id) { return *t.context.editor.song().findPattern(id); };
    const auto firstBefore = patternNow(first), secondBefore = patternNow(second);
    t.carryStopTo({3, 8});
    t.playUntilHeard(second);
    CHECK(t.grid.shownPicture().pattern == withStopAt(firstBefore, {3, 8}));
    t.finger.release();
    CHECK(patternNow(first) == withStopAt(firstBefore, {3, 8}));
    CHECK(patternNow(second) == secondBefore);
    CHECK(t.context.workspace.shownPatternId() == second);
}

TEST_CASE("keys wait while a stop is carried")
{
    GridWithNote t;
    const auto before = t.pattern();
    t.carryStopTo({3, 8});
    t.type(KeyPress{KeyPress::deleteKey});
    t.type(KeyPress{KeyPress::rightKey});
    t.finger.release();
    CHECK(t.pattern() == withStopAt(before, {3, 8}));
}
