#include "TestGrid.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotPosition dragged{3, 6};
constexpr float oneStep = 8.0f; // How far the pointer goes for one semitone.
constexpr int left = Mods::leftButtonModifier, withShift = left | Mods::shiftModifier;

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
    void dragTo(float up, float right = 0, int held = left)
    {
        finger.held = Mods{held};
        finger.dragTo(centreOf(dragged) + juce::Point{right * 39.0f, -up * oneStep});
    }
    int shownPitch() const { return pitchIn(grid.shownPicture().pattern); }
    int pitch() const { return pitchIn(pattern()); }

    // How often the sound swings up in a quarter of a second, which is in step with its pitch.
    int heardSwings()
    {
        constexpr int frames = 44100 / 4;
        listen(frames); // The start of a note is not steady yet.
        std::vector<float> sound(static_cast<size_t>(frames)), other(sound.size());
        context.engine.process(sound.data(), other.data(), frames);
        int swings = 0;
        for (size_t i = 1; i < sound.size(); ++i)
            swings += sound[i - 1] < 0 && sound[i] >= 0 ? 1 : 0;
        return swings;
    }

private:
    static int pitchIn(const Pattern& pattern) { return std::get<Note>(pattern.at(dragged)).pitch.value(); }
};
} // namespace

TEST_CASE("after the second press, a movement up or down changes the pitch by semitones")
{
    GridWithNote t;
    const auto before = t.pattern();
    t.pressTwice(dragged);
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
    CHECK(t.context.workspace.selection() == SlotRect::single(dragged));

    t.context.workspace.undo(); // The whole drag is one step.
    CHECK(t.pattern() == before);
}

TEST_CASE("once a movement up or down has decided for the pitch, only that counts until the release")
{
    GridWithNote t;
    t.pressTwice(dragged);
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
    t.pressTwice(dragged);
    t.dragTo(5.2f);
    t.dragTo(0.5f);
    t.finger.release();
    CHECK(t.context.editor.snapshot() == song);
}

TEST_CASE("with Shift the pitch moves by octaves, from wherever it is by then")
{
    GridWithNote t;
    t.pressTwice(dragged);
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

TEST_CASE("Shift pressed after the second press changes the pitch by octaves, and selects nothing")
{
    for (const auto up : {1.2f, 5.2f}) { // Inside the slot, and at once in the one above.
        GridWithNote t;
        t.pressTwice(dragged);
        t.dragTo(up, 0, withShift);
        const auto expected = 60 + 12 * static_cast<int>(up);
        CHECK(t.shownPitch() == expected);
        CHECK_FALSE(t.grid.shownPicture().selectionBox.has_value());
        t.finger.release();
        CHECK(t.pitch() == expected);
        CHECK(t.context.workspace.selection() == SlotRect::single(dragged));
    }
}

TEST_CASE("a pitch drag that stays inside the slot is not a tap, so it does not move the playhead")
{
    for (const auto isPlaying : {false, true})
        for (const auto drags : {false, true}) {
            GridWithNote t;
            t.tap(dragged);
            if (isPlaying)
                t.context.workspace.togglePlay();
            t.context.toggles.set(Toggle::tapMovesPlayhead, true);
            t.finger.press(t.centreOf(dragged), 200);
            if (drags)
                t.dragTo(1.2f);
            t.finger.release();
            CHECK(t.pitch() == (drags ? 61 : 60));
            t.listen(6000); // A little more than one step.
            CHECK((t.context.workspace.playhead().step >= dragged.step) == !drags);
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
         {Case{118, 30, left, 120}, Case{38, -30, left, 36}, Case{100, 30, withShift, 112},
          Case{50, -30, withShift, 38}, Case{120, 30, withShift, 120}, Case{36, -30, left, 36}}) {
        CAPTURE(before);
        CAPTURE(up);
        GridWithNote t{before};
        t.pressTwice(dragged);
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
    t.pressTwice(dragged);
    t.dragTo(3.2f);
    CHECK(t.shownPitch() == 63);
    t.finger.release();
    CHECK(t.pitch() == 63);
}

TEST_CASE("Escape brings the old pitch back")
{
    GridWithNote t;
    t.pressTwice(dragged);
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
        t.pressTwice(dragged);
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
        t.pressTwice(dragged);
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
    t.pressTwice(dragged);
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

TEST_CASE("while the song plays, changing a pitch is silent")
{
    GridWithNote t;
    t.context.workspace.togglePlay();
    t.pressTwice(dragged);
    t.dragTo(3.2f);
    t.listen(5000);                 // The pressed note fades out.
    CHECK(t.listen(2000) < 0.001f); // The song has not reached the note yet.
    t.finger.release();
    CHECK(t.pitch() == 63);
}

TEST_CASE("keys wait while a pitch is dragged")
{
    GridWithNote t;
    t.pressTwice(dragged);
    t.dragTo(2.2f);
    t.type(KeyPress{KeyPress::deleteKey});
    t.type(KeyPress{KeyPress::rightKey});
    CHECK(t.shownPitch() == 62);
    t.finger.release();
    CHECK(t.pitch() == 62);
    CHECK(t.context.workspace.cursor() == dragged);
}
