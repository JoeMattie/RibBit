// A right drag to the right from a note, a stop or an END mark erases on that track.

#include "../HiddenWindow.h"
#include "SongGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotPosition from{5, 10};
const Slot note{Note{.pitch = Pitch{60}}}, stop{Stop{}}, end{PatternBreak{}};

// A row of notes on each of three tracks, from step 8 to the last one.
struct GridWithRows : test::TestGrid {
    GridWithRows()
    {
        SlotGrid slots;
        for (int track = from.track - 1; track <= from.track + 1; ++track)
            for (int step = 8; step < stepCount; ++step)
                slots.at({track, step}) = note;
        openPattern(slots);
        context.workspace.select(SlotRect::single({1, 1}));
    }
    // Counted in slots from the middle of the one where it begins.
    juce::Point<float> pointAt(float slotsToTheRight, float tracksDown = 0) const
    {
        const auto way = centreOf({from.track + 1, from.step + 1}) - centreOf(from);
        return centreOf(from) + juce::Point{way.x * slotsToTheRight, way.y * tracksDown};
    }
    bool isUntouched(const std::shared_ptr<const Song>& song) const
    {
        return context.editor.snapshot() == song && grid.shownPicture().slots == slots();
    }
};

SlotGrid emptied(SlotGrid slots, int lastStep)
{
    for (int step = from.step; step <= lastStep; ++step)
        slots.at({from.track, step}) = Empty{};
    return slots;
}
} // namespace

TEST_CASE("a right drag to the right empties each slot on its track when the pointer passes its middle")
{
    GridWithRows t;
    const auto before = t.slots();
    const auto song = t.context.editor.snapshot();
    t.pressRight(from);
    struct Stage {
        float right, down;
        int lastStep;
    };
    for (const auto& [right, down, lastStep] :
         {Stage{0.2f, 0, 9}, Stage{0.95f, 0, 9}, Stage{1.05f, 0, 11}, Stage{1.95f, 0, 11}, Stage{2.05f, 0, 12},
          Stage{7.1f, 0, 17}, // Fast, and none is left out.
          Stage{7.1f, -4, 17}, Stage{3, 2, 17}, Stage{-4, 0, 17}, // Nothing comes back.
          Stage{9.1f, 5, 19}}) {
        CAPTURE(right);
        CAPTURE(down);
        t.finger.dragTo(t.pointAt(right, down));
        CHECK(t.grid.shownPicture().slots == emptied(before, lastStep));
        CHECK(t.grid.getMouseCursor() == juce::MouseCursor::LeftRightResizeCursor);
        CHECK(t.context.editor.snapshot() == song); // The song waits for the release.
    }
    t.finger.release();
    CHECK(t.slots() == emptied(before, 19));
    CHECK(t.context.workspace.selection() == SlotRect::single({1, 1}));
    CHECK(t.context.workspace.cursor() == SlotPosition{1, 1});
    CHECK_FALSE(t.isSounding());
    t.context.workspace.undo(); // The whole drag is one step.
    CHECK(t.slots() == before);
}

TEST_CASE("it begins on a stop or an END mark too, erases them on the way, and counts outside the grid")
{
    for (const auto& first : {note, stop, end})
        for (const auto& onTheWay : {stop, end}) {
            GridWithRows t;
            t.put(from, first);
            t.put({from.track, 13}, onTheWay);
            const auto before = t.slots();
            t.pressRight(from);
            t.finger.releaseAt(t.centreOf(from) + juce::Point{9000.0f, 2000.0f}); // Below the grid, too.
            CHECK(t.slots() == emptied(before, stepCount - 1));
        }
}

TEST_CASE("of several selected notes, only those on the track of the drag go")
{
    GridWithRows t;
    const SlotRect selected{.track = from.track - 1, .step = 9, .tracks = 3, .steps = 6};
    t.context.workspace.select(selected);
    const auto before = t.slots();
    t.pressRight(from);
    t.finger.releaseAt(t.pointAt(2.1f, 1));
    CHECK(t.slots() == emptied(before, 12));
    CHECK(t.context.workspace.selection() == selected);
}

TEST_CASE("before the middle of the next slot a note stays, and a stop or an END mark goes only from its own slot")
{
    for (const auto& first : {note, stop, end})
        for (const auto right : {0.3f, 0.8f}) { // In the slot, and in the one beside it.
            CAPTURE(first.index());
            CAPTURE(right);
            GridWithRows t;
            t.put(from, first);
            const auto before = t.slots();
            t.pressRight(from);
            t.finger.dragTo(t.pointAt(right));
            CHECK(t.grid.shownPicture().slots == before);
            t.finger.release();
            const auto isClick = first != note && right < 0.5f;
            CHECK(t.slots() == (isClick ? emptied(before, from.step) : before));
        }
}

TEST_CASE("from the last slot, a right drag to the right does nothing")
{
    for (const auto& last : {note, stop, end}) {
        GridWithRows t;
        constexpr SlotPosition lastOnTrack{from.track, stepCount - 1};
        t.put(lastOnTrack, last);
        const auto song = t.context.editor.snapshot();
        t.pressRight(lastOnTrack);
        t.finger.releaseAt({9000, t.centreOf(lastOnTrack).y});
        CHECK(t.isUntouched(song));
    }
}

TEST_CASE("Escape, or another window in front, brings everything back")
{
    for (const auto isEscape : {true, false}) {
        GridWithRows t;
        const auto song = t.context.editor.snapshot();
        t.pressRight(from);
        t.finger.dragTo(t.pointAt(4));
        if (isEscape)
            t.type(KeyPress{KeyPress::escapeKey});
        else
            t.grid.globalFocusChanged(nullptr);
        CHECK(t.isUntouched(song));
        t.finger.dragTo(t.pointAt(6));
        t.finger.release();
        CHECK(t.isUntouched(song));
    }
}

TEST_CASE("with Shift, a right drag to the right draws a selection box from a filled slot, as any drag does")
{
    for (const auto& first : {note, stop, end}) {
        GridWithRows t;
        t.put(from, first);
        const auto song = t.context.editor.snapshot();
        t.dragHolding(Mods::rightButtonModifier | Mods::shiftModifier, from, {from.track + 1, from.step + 3});
        CHECK(t.isUntouched(song));
        CHECK(t.context.workspace.selection() == SlotRect::spanning(from, {from.track + 1, from.step + 3}));
    }
}

TEST_CASE("a finger or a pen that counts as the right button never erases by dragging")
{
    using Source = juce::MouseInputSource::InputSourceType;
    std::vector sources{Source::mouse, Source::pen};
#if !JUCE_MAC
    sources.push_back(Source::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources) {
        CAPTURE(static_cast<int>(source));
        GridWithRows t;
        const auto song = t.context.editor.snapshot();
        test::HiddenWindow window{t.grid};
        window.button = Mods{Mods::rightButtonModifier};
        window.releaseAt(t.grid, t.pointAt(0), 4000, source); // JUCE drops the first event of a pen.
        window.pressAt(t.grid, t.pointAt(0), 5000, source);
        REQUIRE(t.context.workspace.isDragging());
        window.dragTo(t.grid, t.pointAt(0.3f), 5020, source);
        window.dragTo(t.grid, t.pointAt(3), 5040, source);
        window.releaseAt(t.grid, t.pointAt(3), 5060, source);
        CHECK(t.isUntouched(song) == (source != Source::mouse));
    }
}

TEST_CASE("while the song plays, the erased slots are silent at once, and heard again after Escape")
{
    using test::twoSteps;
    auto song = songWithFourPatterns();
    SlotGrid slots;
    slots.at({3, 0}) = stop;
    slots.at({3, 6}) = slots.at({3, 8}) = note;
    test::fillColumn(song, 0, slots);
    for (const auto takesBack : {false, true}) {
        CAPTURE(takesBack);
        test::SongGrid t{song};
        t.context.workspace.togglePlay();
        t.hear(twoSteps);
        t.pressRight({3, 0});
        t.finger.dragTo(t.centreOf({3, 9}));
        if (takesBack)
            t.type(KeyPress::escapeKey);
        CHECK(t.slots() == slots);
        CHECK((t.listen(4 * twoSteps) > 0.001f) == takesBack); // Up to step 10.
    }
}
