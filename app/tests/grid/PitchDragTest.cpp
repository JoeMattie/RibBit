#include "HiddenWindow.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotPosition dragged{3, 6};
constexpr float oneStep = 8.0f; // How far the pointer goes for one semitone.
constexpr int right = Mods::rightButtonModifier, withShift = right | Mods::shiftModifier;

Note noteWith(int pitch)
{
    return {.pitch = Pitch{pitch}, .velocity = Velocity{90}, .glide = true};
}

// A note, and a stop that ends it.
struct GridWithNote : test::TestGrid {
    explicit GridWithNote(int pitch = 60)
    {
        put(dragged, noteWith(pitch));
        put({dragged.track, dragged.step + 2}, Stop{});
    }

    // This far above the middle of the note, counted in steps of the pitch, and to the right in slots.
    void dragTo(float up, float slotsToTheRight = 0, int held = right)
    {
        finger.held = Mods{held};
        finger.dragTo(centreOf(dragged) + juce::Point{slotsToTheRight * 39.0f, -up * oneStep});
    }
    int shownPitch() const { return pitchIn(grid.shownPicture().pattern); }
    int pitch() const { return pitchIn(pattern()); }

    // In a quarter of a second.
    int heardSwings()
    {
        constexpr int frames = 44100 / 4;
        listen(frames); // The start of a note is not steady yet.
        return test::upwardSwings(hear(frames));
    }

private:
    static int pitchIn(const Pattern& pattern) { return std::get<Note>(pattern.at(dragged)).pitch.value(); }
};
} // namespace

TEST_CASE("a right drag up or down on a note changes its pitch by semitones, and the selection stays where it is")
{
    GridWithNote t;
    const auto before = t.pattern();
    t.pressRight(dragged);
    struct Stage {
        float up;
        int pitch;
    };
    for (const auto& [up, pitch] : {Stage{0.6f, 60}, Stage{1.1f, 61}, Stage{7.5f, 67}, Stage{2.3f, 62}, Stage{0, 60},
                                    Stage{-3.2f, 57}, Stage{4.3f, 64}}) {
        t.dragTo(up);
        CHECK(t.shownPitch() == pitch);
        CHECK(t.pattern() == before); // The song waits for the release.
    }
    t.finger.release();
    auto expected = before;
    expected.at(dragged) = noteWith(64);
    CHECK(t.pattern() == expected);
    CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
    CHECK(t.context.workspace.cursor() == SlotPosition{0, 0});

    t.context.workspace.undo(); // The whole drag is one step.
    CHECK(t.pattern() == before);
}

TEST_CASE("once a movement up or down has decided for the pitch, only that counts until the release")
{
    GridWithNote t;
    t.pressRight(dragged);
    t.dragTo(1.2f);
    t.dragTo(2.2f, 9); // Far to the right.
    CHECK(t.shownPitch() == 62);
    t.finger.releaseAt({9000, t.centreOf(dragged).y - 3.2f * oneStep}); // Outside the grid.
    CHECK(t.pitch() == 63);
}

TEST_CASE("a pitch that is dragged back to where it was adds nothing to undo")
{
    GridWithNote t;
    const auto song = t.context.editor.snapshot();
    t.pressRight(dragged);
    t.dragTo(5.2f);
    t.dragTo(0.5f);
    t.finger.release();
    CHECK(t.context.editor.snapshot() == song);
}

TEST_CASE("with Shift the pitch moves by octaves, from wherever it is by then")
{
    GridWithNote t;
    t.pressRight(dragged);
    t.dragTo(2.2f);
    t.dragTo(3.3f, 0, withShift);
    CHECK(t.shownPitch() == 74);
    t.dragTo(4.4f, 0, withShift);
    CHECK(t.shownPitch() == 86);
    t.dragTo(3.2f); // Lets go of Shift, and comes one semitone down.
    CHECK(t.shownPitch() == 85);
    t.finger.release();
    CHECK(t.pitch() == 85);
}

TEST_CASE("Shift changes the pitch by octaves and selects nothing, also when it is held before the press")
{
    for (const auto heldAtPress : {right, withShift})
        for (const auto up : {1.2f, 5.2f}) { // Inside the slot, and at once in the one above.
            CAPTURE(heldAtPress);
            GridWithNote t;
            t.finger.held = Mods{heldAtPress};
            t.finger.press(t.centreOf(dragged));
            t.dragTo(up, 0, withShift);
            const auto expected = 60 + 12 * static_cast<int>(up);
            CHECK(t.shownPitch() == expected);
            CHECK_FALSE(t.grid.shownPicture().selectionBox.has_value());
            t.finger.release();
            CHECK(t.pitch() == expected);
            CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
        }
}

TEST_CASE("a right drag on a note is never a right click, so the note stays, wherever and however it ends")
{
    struct Case {
        std::string how;
        std::function<void(GridWithNote&)> drag;
    };
    const auto escape = [](GridWithNote& t) {
        t.type(KeyPress{KeyPress::escapeKey});
        t.finger.releaseAt(t.centreOf(dragged));
    };
    const std::vector<Case> cases{
        {"up and back to where it began",
         [](auto& t) {
             t.dragTo(5.2f);
             t.dragTo(0);
             t.finger.release();
         }},
        {"up, less than a semitone",
         [](auto& t) {
             t.dragTo(0.8f);
             t.finger.release();
         }},
        {"up and Escape",
         [=](auto& t) {
             t.dragTo(0.8f);
             escape(t);
         }},
        {"sideways and back to where it began",
         [](auto& t) {
             t.dragTo(0, 3);
             t.dragTo(0);
             t.finger.release();
         }},
        {"sideways, still inside the slot",
         [](auto& t) {
             t.dragTo(0, 0.2f);
             t.finger.release();
         }},
        {"sideways and Escape",
         [=](auto& t) {
             t.dragTo(0, 3);
             escape(t);
         }},
        {"sideways and out of the grid", [](auto& t) { t.finger.releaseAt({9000, t.centreOf(dragged).y}); }},
        {"the release is lost",
         [](auto& t) {
             t.dragTo(5.2f);
             t.finger.moveWithNothingPressed(t.centreOf(dragged));
             t.finger.release();
         }},
    };
    for (const auto& [how, drag] : cases) {
        CAPTURE(how);
        GridWithNote t;
        const auto song = t.context.editor.snapshot();
        t.pressRight(dragged);
        drag(t);
        CHECK(t.context.editor.snapshot() == song); // The same one, so there is nothing to undo either.
        CHECK(t.shownPitch() == 60);
        CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
        CHECK_FALSE(t.isSounding());
    }
}

TEST_CASE("through a window of JUCE, a right drag changes the pitch, and one that comes back leaves the note alone")
{
    for (const auto semitones : {5, 0}) {
        GridWithNote t;
        test::HiddenWindow window{t.grid};
        window.button = Mods{right};
        const auto start = t.centreOf(dragged);
        const auto end = start.translated(0, static_cast<float>(-semitones) * oneStep);
        window.pressAt(t.grid, start, 5000);
        window.dragTo(t.grid, start.translated(0, -7.2f * oneStep), 5020);
        window.dragTo(t.grid, end, 5040);
        window.releaseAt(t.grid, end, 5060);
        CHECK(t.pitch() == 60 + semitones);
    }
}

TEST_CASE("a hand that only shakes during a right click erases the note, also over the edge of its slot")
{
    for (const auto shaking : {juce::Point{0.0f, -3.0f}, juce::Point{3.0f, 3.0f}}) {
        GridWithNote t;
        const auto corner = t.grid.slotPlaces().slot(dragged).getBottomRight() - juce::Point{0.5f, 0.5f};
        t.finger.held = Mods{right};
        t.finger.press(corner);
        t.finger.dragTo(corner + shaking);
        CHECK(t.shownPitch() == 60);
        t.finger.release();
        CHECK(t.pattern().at(dragged) == Slot{Empty{}});
        t.context.workspace.undo();
        CHECK(t.pitch() == 60);
    }
}

TEST_CASE("when the note is gone before the right button moves, the drag does nothing")
{
    for (const auto up : {1.2f, 6.2f}) { // Inside the slot, and beyond it.
        GridWithNote t;
        constexpr SlotPosition stop{dragged.track, dragged.step + 2};
        t.context.workspace.select(SlotRect::single(stop)); // Which a right click would copy.
        t.pressRight(dragged);
        t.put(dragged, Empty{});
        const auto before = t.pattern();
        t.dragTo(up);
        CHECK(t.grid.shownPicture().pattern == before);
        t.finger.release();
        CHECK(t.pattern() == before);
        CHECK(t.context.workspace.selection() == SlotRect::single(stop));
    }
}

TEST_CASE("a pitch drag inside the slot does not move the playhead")
{
    for (const auto isPlaying : {false, true}) {
        GridWithNote t;
        if (isPlaying)
            t.context.workspace.togglePlay();
        t.context.toggles.set(Toggle::tapMovesPlayhead, true);
        t.pressRight(dragged);
        t.dragTo(1.2f);
        t.finger.release();
        CHECK(t.pitch() == 61);
        t.listen(6000); // A little more than one step.
        CHECK(t.context.workspace.playhead().step < dragged.step);
    }
}

TEST_CASE("the pitch stops at the lowest and the highest note, and octaves stay whole")
{
    struct Case {
        int before;
        float up;
        int held;
        int after;
    };
    for (const auto& [before, up, held, after] :
         {Case{118, 30, right, 120}, Case{38, -30, right, 36}, Case{100, 30, withShift, 112},
          Case{50, -30, withShift, 38}, Case{120, 30, withShift, 120}, Case{36, -30, right, 36}}) {
        CAPTURE(before);
        CAPTURE(up);
        GridWithNote t{before};
        t.pressRight(dragged);
        t.dragTo(up, 0, held);
        t.finger.release();
        CHECK(t.pitch() == after);
    }
}

TEST_CASE("the pitch of a drum changes too, which the transpose buttons leave alone")
{
    GridWithNote t;
    auto song = t.context.editor.song();
    song.instruments.front().isDrum = true;
    REQUIRE(t.context.editor.open(song).ok());
    t.settle();
    t.pressRight(dragged);
    t.dragTo(3.2f);
    CHECK(t.shownPitch() == 63);
    t.finger.release();
    CHECK(t.pitch() == 63);
}

TEST_CASE("Escape brings the old pitch back")
{
    GridWithNote t;
    t.pressRight(dragged);
    t.dragTo(6.2f);
    t.type(KeyPress{KeyPress::escapeKey});
    CHECK(t.shownPitch() == 60);
    CHECK_FALSE(t.isSounding());
    t.finger.release();
    CHECK(t.pitch() == 60);
}

TEST_CASE("the pitch that is shown and heard is saved, also when another finger presses +12 during the drag")
{
    for (const auto gridHasHeardOfIt : {true, false}) {
        GridWithNote t;
        t.context.workspace.select(SlotRect::single(dragged));
        t.pressRight(dragged);
        t.dragTo(1.2f);
        REQUIRE(t.shownPitch() == 61);
        const auto heard = t.heardSwings();
        REQUIRE(heard > 0);
        t.context.workspace.transpose(12);
        REQUIRE(t.pitch() == 72);
        if (gridHasHeardOfIt)
            t.settle();
        CHECK(t.shownPitch() == 61);
        CHECK(t.heardSwings() == doctest::Approx(heard).epsilon(0.02));

        t.dragTo(2.2f);
        CHECK(t.shownPitch() == 62);
        CHECK(t.heardSwings() == doctest::Approx(1.06 * heard).epsilon(0.03));
        t.finger.release();
        CHECK(t.shownPitch() == 62);
        CHECK(t.pitch() == 62);

        t.context.workspace.undo(); // Takes back the drag, and then +12.
        CHECK(t.pitch() == 72);
        t.context.workspace.undo();
        CHECK(t.pitch() == 60);
    }
}

TEST_CASE("the note can disappear while it is dragged, and then the release changes nothing")
{
    for (const auto& gone : {Slot{Empty{}}, Slot{Stop{}}}) {
        GridWithNote t;
        t.pressRight(dragged);
        t.dragTo(1.2f);
        t.put(dragged, gone); // As when another finger presses a button.
        const auto before = t.pattern();
        t.dragTo(5.2f);
        CHECK(t.grid.shownPicture().pattern == before);
        t.finger.release();
        CHECK(t.pattern() == before);
    }
}

TEST_CASE("while stopped, the new pitch is heard until the note is let go")
{
    GridWithNote t;
    t.context.toggles.set(Toggle::hearTappedNote, false); // That toggle is about choosing notes.
    t.pressRight(dragged);
    CHECK_FALSE(t.isSounding());
    t.dragTo(1.2f);
    const auto low = t.heardSwings();
    REQUIRE(low > 0);
    t.dragTo(2.4f, 0, withShift);
    REQUIRE(t.shownPitch() == 73);
    CHECK(t.heardSwings() == doctest::Approx(2 * low).epsilon(0.05));
    t.finger.release();
    CHECK_FALSE(t.isSounding());
}

TEST_CASE("keys wait while a pitch is dragged")
{
    GridWithNote t;
    t.pressRight(dragged);
    t.dragTo(2.2f);
    t.type(KeyPress{KeyPress::deleteKey});
    t.type(KeyPress{KeyPress::rightKey});
    CHECK(t.shownPitch() == 62);
    t.finger.release();
    CHECK(t.pitch() == 62);
    CHECK(t.context.workspace.cursor() == SlotPosition{0, 0});
}
