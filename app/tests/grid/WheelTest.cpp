#include "ExamplePatterns.h"
#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "TestGrid.h"

#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

#include <cmath>
#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotPosition turned{3, 6};
constexpr SlotPosition selected{5, 20};
constexpr float notch = 60.0f / 256.0f; // What JUCE reports for a notch, except for an ordinary wheel on a Mac.

juce::MouseWheelDetails wheel(float x, float y, bool isSmooth)
{
    return {.deltaX = x, .deltaY = y, .isReversed = false, .isSmooth = isSmooth, .isInertial = false};
}

// A smooth wheel or a trackpad.
juce::MouseWheelDetails smooth(float notches)
{
    return wheel(0, notches * notch, true);
}

// One notch of an ordinary wheel, up or down. On a Mac its size depends on the speed.
juce::MouseWheelDetails ordinary(int direction)
{
#if JUCE_MAC
    constexpr float size = 0.1f * 10.0f / 256.0f;
#else
    constexpr float size = notch;
#endif
    return wheel(0, static_cast<float>(direction) * size, false);
}

constexpr int untilItRests = 1050; // Milliseconds.
void waitUntilItRests()
{
    test::letTimeGoBy(untilItRests);
}

struct WheelGrid : test::TestGrid {
    explicit WheelGrid(int pitch = 60)
    {
        put(turned, Note{.pitch = Pitch{pitch}, .velocity = Velocity{90}, .glide = true});
        put({turned.track, turned.step + 4}, Stop{});
        put(selected, Note{.pitch = Pitch{48}, .velocity = Velocity{70}});
        tap(selected);
        moveTo(turned);
    }

    void moveTo(SlotPosition slot) { finger.moveWithNothingPressed(centreOf(slot)); }
    void turn(const juce::MouseWheelDetails& details, int modifiers = 0, SlotPosition slot = turned)
    {
        finger.turnWheel(centreOf(slot), details, Mods{modifiers});
        settle();
    }
    void turn(int notches, int modifiers = 0, SlotPosition slot = turned)
    {
        for (int i = 0; i < std::abs(notches); ++i)
            turn(ordinary(notches > 0 ? 1 : -1), modifiers, slot);
    }
    int pitchAt(SlotPosition slot) const { return std::get<Note>(slots().at(slot)).pitch.value(); }
    int pitch() const { return pitchAt(turned); }
    int shownPitch() const { return std::get<Note>(grid.shownPicture().slots.at(turned)).pitch.value(); }

    int undoSteps()
    {
        int steps = 0;
        while (context.editor.canUndo() && ++steps < 50)
            context.workspace.undo();
        return steps;
    }
    void forgetHistory()
    {
        REQUIRE(context.editor.open(context.editor.song()).ok());
        settle();
    }

    // In a quarter of a second.
    int heardSwings()
    {
        constexpr int frames = 44100 / 4;
        hear(frames); // The start of a note is not steady yet.
        return test::upwardSwings(hear(frames));
    }
};
} // namespace

TEST_CASE("a notch of the wheel over a note is a semitone, with Shift an octave, and up is higher")
{
    for (const auto& [notches, modifiers, pitch] : {std::tuple{1, 0, 61},
                                                    {-1, 0, 59},
                                                    {5, 0, 65},
                                                    {-7, 0, 53},
                                                    {1, int{Mods::shiftModifier}, 72},
                                                    {-2, int{Mods::shiftModifier}, 36}}) {
        CAPTURE(notches);
        CAPTURE(modifiers);
        WheelGrid t;
        auto expected = t.slots();
        std::get<Note>(expected.at(turned)).pitch = Pitch{pitch};
        const auto playhead = t.context.workspace.playhead();
        t.turn(notches, modifiers);
        CHECK(t.slots() == expected); // And so it keeps its loudness, instrument and glide.
        CHECK(t.shownPitch() == pitch);

        const auto& workspace = t.context.workspace;
        CHECK(workspace.selection() == SlotRect::single(selected));
        CHECK(workspace.cursor() == selected);
        CHECK(workspace.velocity() == Velocity{70});
        CHECK(workspace.playhead() == playhead);
    }
}

TEST_CASE("the wheel stops at the highest note, octaves stay whole, and the way back starts at once")
{
    struct Case {
        int before;
        int notches;
        int modifiers;
        int after;
    };
    for (const auto& [before, notches, modifiers, after] :
         {Case{118, 6, 0, 120}, Case{100, 3, Mods::shiftModifier, 112},
          Case{50, -3, Mods::shiftModifier, 38}, Case{120, 1, 0, 120}, Case{36, -1, Mods::shiftModifier, 36}}) {
        CAPTURE(before);
        CAPTURE(notches);
        WheelGrid t{before};
        t.turn(notches, modifiers);
        CHECK(t.pitch() == after);
        const auto back = notches > 0 ? -1 : 1;
        t.turn(back);
        CHECK(t.pitch() == after + back);
    }
}

TEST_CASE("the wheel steps down through C-0, Stop and Pattern Break and back up without losing the note")
{
    WheelGrid t{37};
    t.forgetHistory();
    const auto before = t.slots();
    t.turn(-1);
    REQUIRE(t.pitch() == 36);
    t.turn(-1);
    CHECK(t.slots().at(turned) == Slot{Stop{}});
    t.turn(-1);
    CHECK(t.slots().at(turned) == Slot{PatternBreak{}});
    t.turn(-1);
    CHECK(t.slots().at(turned) == Slot{PatternBreak{}});
    t.turn(1);
    CHECK(t.slots().at(turned) == Slot{Stop{}});
    t.turn(1);
    REQUIRE(t.pitch() == 36);
    t.turn(1);
    CHECK(t.slots() == before);
    CHECK_FALSE(t.context.editor.canUndo());
}

TEST_CASE("one wheel run from Pattern Break through Stop to a note takes one Undo")
{
    WheelGrid t;
    t.put(turned, PatternBreak{});
    t.forgetHistory();
    const auto before = t.slots();
    auto expected = before;
    expected.at(turned) = t.context.workspace.nextNote(Pitch{37});
    t.turn(1);
    CHECK(t.slots().at(turned) == Slot{Stop{}});
    t.turn(smooth(2));
    CHECK(t.slots() == expected);
    t.context.workspace.undo();
    CHECK(t.slots() == before);
    CHECK_FALSE(t.context.editor.canUndo());
    t.context.workspace.redo();
    CHECK(t.slots() == expected);
}

TEST_CASE("a fast turn that arrives as one event counts all of its notches, and stops at the highest note")
{
    WheelGrid t{110};
    t.turn(smooth(4));
    CHECK(t.pitch() == 114);
    t.turn(smooth(16));
    CHECK(t.pitch() == 120);
}

TEST_CASE("small movements of a smooth wheel or a trackpad add up to whole notches")
{
    WheelGrid t;
    for (int touch = 0; touch < 3; ++touch) {
        CHECK(t.pitch() == 60);
        t.turn(smooth(0.3f));
    }
    CHECK(t.pitch() == 60);
    t.turn(smooth(0.3f));
    CHECK(t.pitch() == 61);
    t.turn(smooth(-0.9f)); // Only 0.7 below the last whole notch.
    CHECK(t.pitch() == 61);
    t.turn(smooth(-0.5f));
    CHECK(t.pitch() == 60);

    WheelGrid slow;
    for (int piece = 0; piece < 120; ++piece) // The smallest piece that Windows can report.
        slow.turn(smooth(1.0f / 120.0f));
    CHECK(slow.pitch() == 61);
}

TEST_CASE("what is left of a notch is forgotten when the wheel rests, or the pointer leaves the note")
{
    WheelGrid t;
    t.turn(smooth(0.9f));
    t.moveTo({0, 0});
    t.moveTo(turned);
    t.turn(smooth(0.9f));
    CHECK(t.pitch() == 60);
    test::waitInRealTime(untilItRests);
    t.turn(smooth(0.9f));
    CHECK(t.pitch() == 60);
    t.turn(smooth(0.2f));
    CHECK(t.pitch() == 61);
}

TEST_CASE("every event of an ordinary wheel is a notch on a Mac, and elsewhere its size counts")
{
    WheelGrid t;
    t.turn(wheel(0, 0.0039f, false));
    t.turn(wheel(0, 0.12f, false));
#if JUCE_MAC
    CHECK(t.pitch() == 62);
#else
    CHECK(t.pitch() == 60);
    t.turn(wheel(0, 0.12f, false));
    CHECK(t.pitch() == 61);
#endif
}

TEST_CASE("the run-on after a swipe does not count")
{
    WheelGrid t;
    t.turn(smooth(1.2f));
    auto runOn = smooth(3);
    runOn.isInertial = true;
    for (int i = 0; i < 5; ++i)
        t.turn(runOn);
    CHECK(t.pitch() == 61);
}

TEST_CASE("the wheel is turned up when the hand moves up, whichever way the computer scrolls")
{
    WheelGrid t;
    auto natural = smooth(-1);
    natural.isReversed = true;
    t.turn(natural);
    CHECK(t.pitch() == 61);
}

TEST_CASE("a wheel that Shift turned sideways is still an octave, and a sideways one without Shift does nothing")
{
    WheelGrid t;
    t.turn(wheel(notch, 0, true), Mods::shiftModifier);
    CHECK(t.pitch() == 72);
    t.turn(wheel(-2 * notch, 0, true), Mods::shiftModifier);
    CHECK(t.pitch() == 48);
    for (const auto x : {3 * notch, -3 * notch}) {
        t.turn(wheel(x, 0.9f * notch, true)); // A swipe is never quite straight.
        CHECK(t.pitch() == 48);
    }
}

TEST_CASE("one run of the wheel over one note is one step to undo")
{
    WheelGrid t;
    t.forgetHistory();
    const auto before = t.slots();
    t.turn(3);
    t.turn(1, Mods::shiftModifier);
    t.turn(-1);
    REQUIRE(t.pitch() == 74);
    t.context.workspace.undo();
    CHECK(t.slots() == before);
    CHECK_FALSE(t.context.editor.canUndo());
    t.context.workspace.redo();
    CHECK(t.pitch() == 74);
}

TEST_CASE("a run ends when the pointer leaves the note, when the wheel rests, or when something else changes the song")
{
    struct Case {
        std::string what;
        std::function<void(WheelGrid&)> happen;
        int undoSteps;
    };
    for (const auto& [what, happen, undoSteps] :
         {Case{"nothing", [](auto&) {}, 1},
          Case{"the pointer moves on the note",
               [](auto& t) { t.finger.moveWithNothingPressed(t.centreOf(turned).translated(9, -9)); }, 1},
          Case{"the pointer leaves the note and comes back",
               [](auto& t) {
                   t.moveTo({turned.track, turned.step + 1});
                   t.moveTo(turned);
               },
               2},
          Case{"the wheel turns another note", [](auto& t) { t.turn(1, 0, selected); }, 3},
          Case{"the wheel rests", [](auto&) { waitUntilItRests(); }, 2},
          Case{"a key writes a note", [](auto& t) { t.context.workspace.enterNote(Pitch{50}); }, 3},
          Case{"another edit of the same note",
               [](auto& t) {
                   t.context.workspace.change(
                       setVelocity(t.context.workspace.shownPlace(), SlotRect::single(turned), Velocity{20}));
               },
               3},
          Case{"a press on the grid", [](auto& t) { t.tap(selected); }, 2}}) {
        CAPTURE(what);
        WheelGrid t;
        t.forgetHistory();
        t.turn(2);
        happen(t);
        t.turn(2);
        CHECK(t.pitch() == 64);
        CHECK(t.undoSteps() == undoSteps);
        CHECK(t.pitch() == 60);
    }
}

TEST_CASE("the pointer also leaves a note when it leaves the grid")
{
    WheelGrid t;
    t.forgetHistory();
    t.turn(1);
    t.finger.leave();
    t.turn(1);
    CHECK(t.undoSteps() == 2);
}

TEST_CASE("Undo in the middle of a run takes back what the wheel did so far, and what follows is a step of its own")
{
    for (const auto gridHasHeardOfIt : {true, false}) {
        WheelGrid t;
        t.forgetHistory();
        t.turn(5);
        t.context.workspace.undo();
        if (gridHasHeardOfIt)
            t.settle();
        CHECK(t.pitch() == 60);
        t.turn(2);
        CHECK(t.pitch() == 62);
        CHECK(t.undoSteps() == 1);
        CHECK(t.pitch() == 60);
    }
}

TEST_CASE("in the middle of a run, the open song is what the screen shows")
{
    WheelGrid t;
    auto& editor = t.context.editor;
    t.forgetHistory();
    REQUIRE_FALSE(editor.hasUnsavedChanges());
    const auto saved = editor.snapshot();
    t.turn(2);
    // What is saved, exported, asked about on closing and kept for a crash comes from here.
    CHECK(std::get<Note>(editor.snapshot()->patterns.front().at(turned)).pitch.value() == t.shownPitch());
    CHECK(editor.hasUnsavedChanges());
    CHECK(editor.canUndo());

    t.turn(-2);
    CHECK(*editor.snapshot() == *saved);
    CHECK_FALSE(editor.hasUnsavedChanges());
    CHECK_FALSE(editor.canUndo()); // It did nothing in the end.
}

TEST_CASE("the wheel passes empty slots and labels to the page")
{
    struct Page final : juce::Component {
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override { ++turns; }
        int turns = 0;
    } page;
    WheelGrid t;
    page.addAndMakeVisible(t.grid);
    const auto song = t.context.editor.snapshot();
    const auto label = t.centreOf({3, 0}).withX(4), numbers = t.centreOf({0, 9}).withY(4);
    int turns = 0;
    for (const auto point : {t.centreOf({0, 0}), label, numbers}) {
        t.finger.turnWheel(point, ordinary(1));
        CHECK(page.turns == ++turns);
    }
    t.turn(1);
    CHECK(page.turns == turns); // The note keeps its notch for itself.
    page.removeChildComponent(&t.grid);
    t.context.workspace.undo();
    CHECK(*t.context.editor.snapshot() == *song);
}

TEST_CASE("during a press or a drag, the wheel does nothing")
{
    struct Case {
        std::string what;
        std::function<void(WheelGrid&)> begin;
    };
    for (const auto& [what, begin] : {Case{"a press on the note", [](auto& t) { t.finger.press(t.centreOf(turned)); }},
                                      Case{"a right press on another slot",
                                           [](auto& t) {
                                               t.finger.held = Mods{Mods::rightButtonModifier};
                                               t.finger.press(t.centreOf({0, 0}));
                                           }},
                                      Case{"a press on the wheel itself",
                                           [](auto& t) {
                                               t.finger.held = Mods{Mods::middleButtonModifier};
                                               t.finger.press(t.centreOf(turned));
                                           }},
                                      Case{"a drag of another note",
                                           [](auto& t) {
                                               t.finger.press(t.centreOf(selected));
                                               t.finger.dragTo(t.centreOf({6, 25}));
                                           }},
                                      Case{"a drag that Escape ended, with the button still down", [](auto& t) {
                                               t.finger.press(t.centreOf(selected));
                                               t.finger.dragTo(t.centreOf({6, 25}));
                                               t.type(KeyPress{KeyPress::escapeKey});
                                           }}}) {
        CAPTURE(what);
        WheelGrid t;
        begin(t);
        const auto song = t.context.editor.snapshot();
        t.turn(2, t.finger.held.getRawFlags());
        CHECK(t.context.editor.snapshot() == song);
        CHECK(t.pitch() == 60);
    }
}

TEST_CASE("the wheel changes a drum too, which the transpose buttons leave alone")
{
    WheelGrid t;
    auto song = t.context.editor.song();
    song.instruments.front().isDrum = true;
    REQUIRE(t.context.editor.open(song).ok());
    t.settle();
    t.turn(3);
    CHECK(t.pitch() == 63);
}

TEST_CASE("each new pitch of the wheel is heard at once, until the run ends")
{
    const std::vector<std::pair<std::string, std::function<void(WheelGrid&)>>> ends{
        {"the wheel rests", [](auto&) { waitUntilItRests(); }},
        {"the pointer leaves the note", [](auto& t) { t.moveTo({0, 0}); }},
        {"the pointer leaves the grid", [](auto& t) { t.finger.leave(); }},
        {"a press on an empty slot", [](auto& t) { t.finger.press(t.centreOf({0, 0})); }},
        {"Undo",
         [](auto& t) {
             t.context.workspace.undo();
             t.settle();
         }},
    };
    for (const auto& [what, end] : ends) {
        CAPTURE(what);
        WheelGrid t;
        t.context.toggles.set(Toggle::hearTappedNote, false); // That toggle is about choosing notes.
        t.turn(smooth(0.5f));
        CHECK_FALSE(t.isSounding()); // Nothing new to hear yet.
        t.turn(smooth(0.5f));
        const auto low = t.heardSwings();
        REQUIRE(low > 0);
        t.turn(1, Mods::shiftModifier);
        CHECK(t.heardSwings() == doctest::Approx(2 * low).epsilon(0.05));
        end(t);
        CHECK_FALSE(t.isSounding());
    }
}

TEST_CASE("at the highest note, another notch does not strike the note again")
{
    WheelGrid t{119};
    t.turn(1);
    t.moveTo({0, 0});
    REQUIRE_FALSE(t.isSounding());
    t.moveTo(turned);
    t.turn(1);
    CHECK_FALSE(t.isSounding());
}

TEST_CASE("through a window of JUCE, the wheel reaches a note that lies under the playhead line")
{
    test::TestGrid t;
    t.put({3, 0}, Note{.pitch = Pitch{60}});
    REQUIRE(t.context.toggles.playheadStyle() == PlayheadStyle::line);
    test::HiddenWindow window{t.grid};
    window.turnWheelAt(t.grid, t.centreOf({3, 0}).withX(t.grid.slotPlaces().slot({3, 0}).getX() + 1), ordinary(1),
                       5000);
    CHECK(std::get<Note>(t.slots().at({3, 0})).pitch.value() == 61);
}

namespace {
constexpr int oneStep = 5513; // At 120 beats per minute.

// The first note is the one to turn. The other track is heard, or the track of that note, but not both.
struct PlayingGrid : test::TestGrid {
    explicit PlayingGrid(int silentTrack)
    {
        auto song = context.editor.song();
        SlotGrid slots;
        slots.at({3, 0}) = Note{.pitch = Pitch{60}};
        slots.at({3, 12}) = Stop{};
        slots.at({0, 0}) = Note{.pitch = Pitch{48}};
        test::fillColumn(song, 0, slots);
        song.tracks.at(silentTrack).volume = Volume{0};
        REQUIRE(context.workspace.openSong(song).ok());
        settle();
        context.workspace.togglePlay();
    }

    void turn(int modifiers = 0) { finger.turnWheel(centreOf({3, 0}), ordinary(1), Mods{modifiers}); }
    int swings()
    {
        hear(oneStep); // The pitch before fades out.
        return test::upwardSwings(hear(oneStep));
    }
};
} // namespace

TEST_CASE("while the song plays, each notch is heard at once")
{
    PlayingGrid t{0};
    t.hear(2 * oneStep);
    const auto before = t.swings();
    REQUIRE(before > 0);
    t.hear(10 * oneStep); // Past the stop on that track, so that the song's own note is over.
    t.turn(Mods::shiftModifier);
    CHECK(t.swings() == doctest::Approx(2 * before).epsilon(0.05));
    t.finger.leave();
    t.hear(oneStep);
    CHECK(t.listen(1000) < 0.001f);
}

TEST_CASE("while the song plays, the wheel changes no sample of the other tracks")
{
    PlayingGrid t{3}, untouched{3};
    for (int turn = 0; turn < 4; ++turn) {
        t.turn();
        const auto heard = untouched.hear(2 * oneStep);
        CHECK(test::loudest(heard) > 0.001f);
        const bool isSame = t.hear(2 * oneStep) == heard; // Without printing thousands of samples.
        CHECK(isSame);
    }
}

TEST_CASE("when the song goes on to another column, the rest of the turn does not change a note there")
{
    WheelGrid t;
    const auto first = t.context.workspace.shownPlace();
    auto song = t.context.editor.song();
    const auto second = test::appendColumn(song);
    test::fillColumn(song, second, t.slots());
    REQUIRE(t.context.editor.open(song).ok());
    t.settle();
    t.turn(2);
    t.playUntilHeard(second);
    REQUIRE(t.context.workspace.shownPlace() == second);
    t.turn(3);
    CHECK(t.pitch() == 60);
    CHECK(std::get<Note>(t.slotsAt(first).at(turned)).pitch.value() == 62);

    waitUntilItRests();
    t.turn(1);
    CHECK(t.pitch() == 61);
    CHECK(t.undoSteps() == 2);
}

TEST_CASE("a song that is opened in the middle of a run is not changed by the rest of the turn")
{
    WheelGrid t;
    t.turn(2);
    auto other = t.context.editor.song();
    other.patterns.front().identity = Identity{}; // As a song from a file has it.
    REQUIRE(t.context.workspace.openSong(other).ok());
    t.settle();
    t.turn(3);
    CHECK(t.context.editor.song() == other);
    CHECK_FALSE(t.context.editor.canUndo());
}

TEST_CASE("a notch while the screen catches up to a place taken out of the order is heard like any other, and the next "
          "notches work")
{
    test::TestGrid t;
    constexpr int stepFrames = 5513; // At 120 beats per minute.
    auto& workspace = t.context.workspace;
    auto song = t.context.editor.song();
    const auto base = song.patterns.front();
    song.patterns.clear();
    song.order.clear();
    for (const auto id : {PatternId{1}, PatternId{2}, PatternId{3}}) {
        auto pattern = base;
        pattern.id = id;
        pattern.identity = Identity{};
        pattern.at(inPattern(turned)) = Note{.pitch = Pitch{60 + static_cast<int>(id)}, .velocity = Velocity{90}};
        pattern.at({0, 4}) = PatternBreak{};
        song.patterns.push_back(pattern);
        if (id != PatternId{3})
            song.order.push_back(Column::with(id, rowOf(turned.track)));
    }
    REQUIRE(workspace.openSong(song).ok());
    t.settle();
    REQUIRE(workspace.change(insertInOrder(2, Column::with(PatternId{3}, rowOf(turned.track)))));
    t.settle();
    workspace.showPlace(1);
    workspace.togglePlay();
    t.hear(stepFrames);

    // The engine goes on into the third place before the screen hears of it.
    std::vector<float> left(3 * stepFrames), right(left.size());
    t.context.engine.process(left.data(), right.data(), static_cast<int>(left.size()));
    REQUIRE(t.context.engine.playhead().position.place == 2);

    // Undo takes that place out of the order before the screen hears where playback went.
    workspace.undo();
    t.settle();
    t.hear(0);
    REQUIRE(workspace.shownPlace() == 1);
    workspace.togglePlay();
    REQUIRE_FALSE(workspace.isPlaying());

    t.finger.turnWheel(t.centreOf(turned), ordinary(1), Mods{});
    t.settle();
    const auto pitchIn = [&](PatternId id) {
        return std::get<Note>(t.context.editor.song().findPattern(id)->at(inPattern(turned))).pitch.value();
    };
    CHECK(pitchIn(PatternId{2}) == 63);
    CHECK(pitchIn(PatternId{3}) == 63);
    CHECK(t.isSounding()); // Until the wheel rests.

    for (int extra = 0; extra < 2; ++extra) {
        t.finger.turnWheel(t.centreOf(turned), ordinary(1), Mods{});
        t.settle();
    }
    CHECK(pitchIn(PatternId{2}) == 65);
    waitUntilItRests();
    CHECK_FALSE(t.isSounding());
}

TEST_CASE("a scroll crossing the sole selected note never edits it")
{
    WheelGrid t;
    t.forgetHistory();
    t.context.workspace.select(SlotRect::single(turned));
    SUBCASE("empty slot") { t.turn(1, 0, {0, 0}); }
    SUBCASE("another note") { t.turn(1, 0, selected); }
    t.turn(1);
    CHECK(t.pitchAt(selected) == 48);
    CHECK(t.pitch() == 60);
    CHECK_FALSE(t.context.editor.canUndo());
}

TEST_CASE("leaving the selected note ends editing even on immediate return")
{
    WheelGrid t;
    t.forgetHistory();
    t.context.workspace.select(SlotRect::single(turned));
    t.turn(smooth(1));
    REQUIRE(t.pitch() == 61);
    SUBCASE("leave the grid") { t.finger.leave(); }
    SUBCASE("move between notches") { t.moveTo(selected); }
    SUBCASE("wheel elsewhere") { t.turn(smooth(1), 0, {0, 0}); }
    t.moveTo(turned);
    t.turn(smooth(1));
    CHECK(t.pitch() == 61);
    CHECK(t.undoSteps() == 1);
    CHECK(t.pitch() == 60);
}
