#include "SongGrid.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotPosition place{3, 10};
constexpr float oneStep = 8.0f; // How far the pointer goes for one semitone.
constexpr int right = Mods::rightButtonModifier;
const Slot stop{Stop{}};

struct Ear final : Workspace::Listener {
    explicit Ear(Workspace& toHear) : workspace(toHear) { workspace.addListener(this); }
    ~Ear() override { workspace.removeListener(this); }
    void messageToShow(const juce::String& text) override { messages.add(text); }
    Workspace& workspace;
    juce::StringArray messages;
};

struct GridWithStop : test::SevenInstrumentGrid {
    GridWithStop()
    {
        put(place, stop);
        context.workspace.setInstrument(InstrumentNumber{4});
        context.workspace.setVelocity(Velocity{55});
        pressRight(place);
    }

    void dragUp(float points, int held = right)
    {
        finger.held = Mods{held};
        finger.dragTo(centreOf(place) - juce::Point{0.0f, points});
    }
    static Slot noteAt(int pitch)
    {
        return Note{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{4}, .velocity = Velocity{55}};
    }
    Slot shown() const { return grid.shownPicture().slots.at(place); }
};
} // namespace

TEST_CASE("a right drag up or down on a stop makes it a note of the chosen instrument and velocity, in one undo step")
{
    for (const auto semitones : {1, 7, -1, -4}) {
        CAPTURE(semitones);
        GridWithStop t;
        const auto before = t.slots();
        t.dragUp(static_cast<float>(semitones) * oneStep);
        CHECK(t.shown() == t.noteAt(60 + semitones));
        CHECK(t.slots() == before); // The song waits for the release.
        t.finger.release();
        auto expected = before;
        expected.at(place) = t.noteAt(60 + semitones);
        CHECK(t.slots() == expected);
        CHECK(t.context.workspace.selection() == SlotRect::single({0, 0}));
        t.context.workspace.undo();
        CHECK(t.slots() == before);
    }
}

TEST_CASE("the new note starts from the nearest note before it on its track, whatever stands between")
{
    struct Before {
        SlotPosition slot;
        Slot contents;
    };
    struct Case {
        std::vector<Before> before;
        int pitch; // One step up.
    };
    const auto note = [](int pitch) { return Slot{Note{.pitch = Pitch{pitch}}}; };
    const std::vector<Case> cases{
        {{}, 61},
        {{{{place.track, 0}, note(48)}}, 49},
        {{{{place.track, 0}, note(48)}, {{place.track, 9}, note(72)}}, 73},
        {{{{place.track, 4}, note(48)}, {{place.track, 5}, stop}, {{place.track, 6}, Slot{PatternBreak{}}}}, 49},
        {{{{place.track, 11}, note(48)}, {{place.track - 1, 9}, note(72)}}, 61}, // Behind it, and on another track.
        {{{{place.track, 2}, note(120)}}, 120},                                  // The highest note there is.
    };
    for (const auto& [before, pitch] : cases) {
        CAPTURE(pitch);
        GridWithStop t;
        for (const auto& [slot, contents] : before)
            t.put(slot, contents);
        t.dragUp(oneStep);
        CHECK(t.shown() == t.noteAt(pitch));
        CHECK(t.isSounding());
        t.finger.release();
        CHECK(t.slots().at(place) == t.noteAt(pitch));
        CHECK_FALSE(t.isSounding());
    }
}

TEST_CASE("a stop stays a stop for less than one step of the drag, and then a right click still erases it")
{
    GridWithStop t;
    t.dragUp(oneStep - 0.5f);
    CHECK(t.shown() == stop);
    CHECK_FALSE(t.isSounding());
    t.finger.release();
    CHECK(t.slots() == SlotGrid{});
}

TEST_CASE("once a stop has become a note, going back leaves a note")
{
    GridWithStop t;
    t.dragUp(3.2f * oneStep);
    t.dragUp(0);
    CHECK(t.shown() == t.noteAt(60));
    t.finger.release();
    CHECK(t.slots().at(place) == t.noteAt(60));
}

TEST_CASE("with Shift the new note goes by octaves")
{
    GridWithStop t;
    t.dragUp(2.2f * oneStep, right | Mods::shiftModifier);
    CHECK(t.shown() == t.noteAt(84));
    t.dragUp(3.2f * oneStep); // Lets go of Shift, and goes on by a semitone.
    t.finger.release();
    CHECK(t.slots().at(place) == t.noteAt(85));
}

TEST_CASE("Escape during the drag brings the stop back")
{
    GridWithStop t;
    const auto song = t.context.editor.snapshot();
    t.dragUp(4.2f * oneStep);
    t.type(KeyPress{KeyPress::escapeKey});
    CHECK(t.shown() == stop);
    CHECK_FALSE(t.isSounding());
    t.finger.release();
    CHECK(t.context.editor.snapshot() == song);
}

TEST_CASE("of several selected slots, only the stop under the pointer changes")
{
    GridWithStop t;
    t.put({place.track, 9}, Note{});
    t.put({place.track, 11}, stop);
    t.finger.release();
    t.put(place, stop);
    const SlotRect selected{.track = place.track, .step = 9, .tracks = 1, .steps = 3};
    t.context.workspace.select(selected);
    auto expected = t.slots();
    t.pressRight(place);
    t.dragUp(2.2f * oneStep);
    t.finger.release();
    const auto start = std::get<Note>(expected.at({place.track, 9})).pitch.value();
    auto made = std::get<Note>(t.slots().at(place));
    CHECK(made.pitch == Pitch{start + 2});
    expected.at(place) = made;
    CHECK(t.slots() == expected);
    CHECK(t.context.workspace.selection() == selected);
}

TEST_CASE("without a sound for the new note the stop stays, and a message says why")
{
    GridWithStop t;
    t.context.workspace.setInstrument(InstrumentNumber{9});
    const auto song = t.context.editor.snapshot();
    Ear ear{t.context.workspace};
    t.dragUp(oneStep);
    t.dragUp(3 * oneStep);
    t.dragUp(0);
    t.finger.release();
    CHECK(t.context.editor.snapshot() == song);
    CHECK(ear.messages == juce::StringArray{"Choose a sound first."});
}

TEST_CASE("when the stop goes during the drag, the release changes nothing, and nothing sounds any more")
{
    for (const auto& now : {Slot{Empty{}}, Slot{Note{}}}) {
        CAPTURE(now.index());
        GridWithStop t;
        t.dragUp(1.2f * oneStep);
        t.put(place, now); // As when another finger presses a button.
        const auto before = t.slots();
        t.dragUp(5.2f * oneStep);
        CHECK(t.grid.shownPicture().slots == before);
        CHECK_FALSE(t.isSounding());
        t.finger.release();
        CHECK(t.slots() == before);
    }
}

TEST_CASE("while the song plays, it plays the new note already during the drag, and not after Escape")
{
    using test::twoSteps;
    auto song = songWithFourPatterns();
    SlotGrid slots;
    slots.at(test::dragged) = stop; // On step 4.
    test::fillColumn(song, 0, slots);
    test::SongGrid t{song};
    t.context.workspace.togglePlay();
    t.hear(twoSteps / 2);
    t.pressRight(test::dragged);
    t.dragUp(2.2f);
    CHECK(t.listen(twoSteps / 2) > 0.001f); // At once, beside the song.
    t.context.workspace.letGoOfNotes();     // So that only the song is heard. The drag goes on.
    t.hear(twoSteps / 2);
    CHECK(t.listen(twoSteps / 4) < 0.001f);
    t.hear(twoSteps / 2);
    CHECK(t.listen(twoSteps) > 0.001f);

    t.type(KeyPress::escapeKey);
    t.context.workspace.togglePlay();
    t.hear(test::oneRound);
    t.context.workspace.togglePlay();
    CHECK(t.listen(test::oneRound) < 0.001f);
}
