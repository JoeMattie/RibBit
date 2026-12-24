#include "TestGrid.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotPosition start{3, 6};
constexpr float oneStep = 8.0f; // How far the pointer goes for one semitone.
constexpr int left = Mods::leftButtonModifier, withShift = left | Mods::shiftModifier;

Note noteWith(int pitch)
{
    return {.pitch = Pitch{pitch}, .velocity = Velocity{90}, .glide = true};
}

// A note of 3 steps.
struct GridWithTail : test::TestGrid {
    explicit GridWithTail(int pitch = 60)
    {
        put(start, noteWith(pitch));
        put({start.track, start.step + 1}, Hold{});
        put({start.track, start.step + 2}, Hold{});
    }

    // This far above the middle of the note, counted in steps of the pitch, and to the right in slots.
    void dragTo(float up, float right = 0, int held = left)
    {
        finger.held = Mods{held};
        finger.dragTo(centreOf(start) + juce::Point{right * 39.0f, -up * oneStep});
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
    static int pitchIn(const Pattern& pattern)
    {
        CHECK(pattern.at({start.track, start.step + 1}) == Slot{Hold{}}); // The tail always stays.
        CHECK(pattern.at({start.track, start.step + 2}) == Slot{Hold{}});
        return std::get<Note>(pattern.at(start)).pitch.value();
    }
};
} // namespace

TEST_CASE("after the second press, a movement up or down changes the pitch by semitones and keeps the tail")
{
    GridWithTail t;
    const auto before = t.pattern();
    t.pressTwice(start);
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
    expected.at(start) = noteWith(64);
    CHECK(t.pattern() == expected);
    CHECK(t.context.workspace.selection() == SlotRect::single(start));

    t.context.workspace.undo(); // The whole drag is one step.
    CHECK(t.pattern() == before);
}

TEST_CASE("the first movement decides between pitch and length for the whole drag")
{
    GridWithTail t;
    t.pressTwice(start);
    t.dragTo(1.2f);
    t.dragTo(2.2f, 9); // Far to the right.
    CHECK(t.shownPitch() == 62);
    t.finger.release();
    CHECK(t.pitch() == 62);

    t.pressTwice(start);
    t.dragTo(0, 0.2f);
    t.dragTo(9.2f, 2);
    t.finger.release();
    CHECK(t.pitch() == 62);
}

TEST_CASE("when something else transposes the note during the drag, the release saves the pitch that is shown")
{
    for (const int pitch : {60, 90}) // An octave and a half above the second one is out of range.
        for (const float up : {3.2f, 7.2f}) {
            CAPTURE(pitch);
            CAPTURE(up);
            GridWithTail t{pitch};
            t.context.workspace.select(SlotRect::single(start));
            t.pressTwice(start);
            t.dragTo(2.2f);
            t.context.workspace.transpose(12);
            t.settle();
            CHECK(t.shownPitch() == t.pitch() + 2);
            t.dragTo(up);
            const auto shown = t.shownPitch();
            t.finger.release();
            CHECK(t.pitch() == shown);
        }
}

TEST_CASE("a pitch that is dragged back to where it was adds nothing to undo")
{
    GridWithTail t;
    const auto song = t.context.editor.snapshot();
    t.pressTwice(start);
    t.dragTo(5.2f);
    t.dragTo(0.5f);
    t.finger.release();
    CHECK(t.context.editor.snapshot() == song);
}

TEST_CASE("with Shift the pitch moves by octaves, from wherever it is by then")
{
    GridWithTail t;
    t.pressTwice(start);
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
        GridWithTail t{before};
        t.pressTwice(start);
        t.dragTo(up, 0, held);
        t.finger.release();
        CHECK(t.pitch() == after);
    }
}

TEST_CASE("the pitch of a drum changes too, which the transpose buttons leave alone")
{
    GridWithTail t;
    auto song = t.context.editor.song();
    song.instruments.front().isDrum = true;
    REQUIRE(t.context.editor.open(song).ok());
    t.settle();
    t.pressTwice(start);
    t.dragTo(3.2f);
    CHECK(t.shownPitch() == 63);
    t.finger.release();
    CHECK(t.pitch() == 63);
}

TEST_CASE("Escape brings the old pitch back")
{
    GridWithTail t;
    t.pressTwice(start);
    t.dragTo(6.2f);
    t.type(KeyPress{KeyPress::escapeKey});
    CHECK(t.shownPitch() == 60);
    CHECK_FALSE(t.isSounding());
    t.finger.release();
    CHECK(t.pitch() == 60);
}

TEST_CASE("the note can disappear while it is dragged, and then the release changes nothing")
{
    GridWithTail t;
    t.pressTwice(start);
    t.dragTo(1.2f);
    t.put(start, Empty{}); // As when another finger presses a button.
    const auto before = t.pattern();
    t.dragTo(5.2f);
    t.finger.release();
    CHECK(t.pattern() == before);
}

TEST_CASE("while stopped, the new pitch is heard until the note is let go")
{
    GridWithTail t;
    t.context.toggles.set(Toggle::hearTappedNote, false); // That toggle is about choosing notes.
    t.pressTwice(start);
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
    GridWithTail t;
    t.context.workspace.togglePlay();
    t.pressTwice(start);
    t.dragTo(3.2f);
    CHECK(t.listen(2000) < 0.001f); // The song is still on step 1.
    t.finger.release();
    CHECK(t.pitch() == 63);
}
