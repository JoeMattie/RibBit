#include "SinglePatterns.h"

#include "core/edit/AutomationCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr float silent = 0.0001f;

Song emptySong(const char* name)
{
    Song song = songWithFourPatterns();
    song.name = name;
    return song;
}

/// Two columns of four steps, with notes on each step. The first one has patterns in all rows.
Song songNamed(const char* name)
{
    Song song = emptySong(name);
    song.order.push_back(Column::with(PatternId{2}));
    for (const std::size_t pattern : {0u, 1u}) {
        for (int step = 0; step < 4; ++step)
            song.patterns.at(pattern).at({0, step}) = noteWith(60 + step);
        song.patterns.at(pattern).at({1, 4}) = PatternBreak{};
    }
    return song;
}

/// All that a person sees of a song beside its notes, but for what both songs share.
struct Seen {
    explicit Seen(const Workspace& now)
        : place(now.shownPlace()),
          row(now.selectedRow()),
          group(now.group()),
          groupToDelete(now.groupToDelete()),
          isLooping(now.isLooping()),
          side(now.side()),
          instrument(now.instrument()),
          velocity(now.velocity()),
          playingPlace(now.playhead().place)
    {
    }
    bool operator==(const Seen&) const = default;

    int place;
    std::optional<int> row;
    std::optional<PlaceRange> group, groupToDelete;
    bool isLooping;
    PatternSide side;
    InstrumentNumber instrument;
    Velocity velocity;
    std::optional<int> playingPlace;
};

/// A is in view, and B waits.
struct TwoSongs : Rig {
    TwoSongs()
    {
        REQUIRE(workspace.openSong(songNamed("A")).ok());
        deliverChanges();
    }

    void change()
    {
        const std::string left = name();
        workspace.swapSong(other);
        CHECK(name() != left);
        CHECK(other.snapshot()->name == left);
        deliverChanges();
    }
    std::string name() const { return app.editor.song().name; }

    Workspace& workspace = app.workspace;
    SongAside other{songNamed("B")};
};

} // namespace

TEST_CASE("each of two songs comes back just as it was left, and the other one begins as if it had been opened")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    const Seen opened(workspace);
    workspace.selectInOrder(1, 2);
    workspace.setInstrument(InstrumentNumber{4});
    workspace.setVelocity(Velocity{50});
    workspace.setGroup(PlaceRange{0, 1});
    workspace.setLooping(true);
    workspace.showSide(PatternSide::automation);
    const Seen leftA(workspace);
    REQUIRE_FALSE(leftA == opened);

    rig.change();
    CHECK(Seen(workspace) == opened);
    workspace.selectInOrder(1, std::nullopt);
    workspace.setInstrument(InstrumentNumber{7});
    const Seen leftB(workspace);

    rig.change();
    CHECK(Seen(workspace) == leftA);
    rig.change();
    CHECK(Seen(workspace) == leftB);
}

TEST_CASE("the listeners hear of the other song, also when everything stands at the same place in it")
{
    TwoSongs rig;
    const Ear ear(rig.workspace);
    rig.change();
    CHECK(ear.patternChanges == 1);
    CHECK(ear.selectionChanges > 0);
    CHECK(ear.modeChanges > 0);
    CHECK(ear.message.isEmpty());
}

TEST_CASE("Undo in a song that has come back also brings back what was selected there")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    const SlotRect selected = SlotRect::spanning({0, 0}, {0, 1});
    workspace.select(selected);
    workspace.cloneToTheRight();
    const SlotRect copy = workspace.selection();
    REQUIRE(copy != selected);
    rig.change();
    workspace.undo();
    CHECK(rig.app.editor.song() == songNamed("B"));
    workspace.select(selected);
    workspace.cloneToTheRight();
    REQUIRE(workspace.selection() == copy);
    rig.change();
    workspace.undo();
    CHECK(rig.app.editor.song() == songNamed("A"));
    CHECK(workspace.selection() == selected);
}

TEST_CASE("Undo of a pattern copied by right click selects its source, also when the other song has got a copy since")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    const OrderSlot source{0, 0}, copy{1, 3};
    for (int song = 0; song < 2; ++song) {
        workspace.selectInOrder(source.place, source.row);
        REQUIRE(workspace.change(copyPatternTo(source, copy, CopyOfPattern::withNewNumber)));
        workspace.selectRightClickCopy(copy, source);
        rig.change();
    }
    for (const char* name : {"A", "B"}) {
        CAPTURE(name);
        REQUIRE(workspace.selectedSlot() == copy);
        workspace.undo();
        CHECK(rig.app.editor.song() == songNamed(name));
        CHECK(workspace.selectedSlot() == source);
        rig.change();
    }
}

TEST_CASE("both songs share the cursor, the selection and the step of the playhead")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    workspace.tapSlot({9, 2});
    const SlotRect selected = SlotRect::spanning({9, 3}, {10, 5});
    workspace.select(selected);
    const SlotPosition cursor = workspace.cursor();
    rig.change();
    CHECK(workspace.selection() == selected);
    CHECK(workspace.cursor() == cursor);
    CHECK(workspace.playhead() == PlayPosition{0, 2});
    workspace.tapSlot({5, 3});
    rig.change();
    CHECK(workspace.selection() == SlotRect::single({5, 3}));
    CHECK(workspace.playhead() == PlayPosition{0, 3});
}

TEST_CASE("with Track Lock, the instrument of a song is the one of the track where the shared cursor is")
{
    TwoSongs rig;
    Song locked = emptySong("B");
    REQUIRE(switchTrackLockOn(locked.instruments.front()).change(locked).ok());
    rig.other = SongAside(locked);
    rig.workspace.select(SlotRect::single({6, 0}));
    rig.change();
    CHECK(rig.workspace.instrument() == instrumentOfTrack(6));
}

TEST_CASE("a song that plays goes on in the background, and its step goes over the pattern in view")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(2);
    rig.run(100);
    REQUIRE(workspace.playhead() == PlayPosition{0, 2});
    rig.change();
    CHECK(workspace.isPlayingInBackground());
    CHECK_FALSE(workspace.isPlaying());
    CHECK(workspace.playhead() == PlayPosition{0, 2});
    CHECK(rig.run(480) > 0.01f);
    rig.playStepByStep(1);
    CHECK(workspace.playhead() == PlayPosition{0, 3});
    rig.playStepByStep(2); // It is in its second column now.
    CHECK(rig.app.heard.heardInBackground().position == PlayPosition{1, 1});
    CHECK(workspace.playhead() == PlayPosition{0, 1});
    CHECK(workspace.shownPlace() == 0);
    workspace.showPlace(1);
    rig.playStepByStep(1);
    CHECK(workspace.playhead() == PlayPosition{1, 2});
    CHECK(workspace.shownPlace() == 1);

    rig.change();
    CHECK(workspace.isPlaying());
    CHECK_FALSE(workspace.isPlayingInBackground());
    CHECK(workspace.playhead() == PlayPosition{1, 2});
    workspace.togglePlay();
    rig.playStepByStep(2);
    rig.change();
    CHECK_FALSE(workspace.isPlayingInBackground());
    CHECK(workspace.playhead().step == 2); // Where the other one was stopped.
}

TEST_CASE("the page goes to the column that is heard when its song comes back, if it went along before")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(1);
    REQUIRE(workspace.shownPlace() == 0);
    int steps = 4, heardThen = 1, expected = 1;
    SUBCASE("it did") {}
    SUBCASE("it was about to, after a jump")
    {
        workspace.goToPlace(1);
        heardThen = expected = 0; // The music has gone through that column and on to the first one.
    }
    SUBCASE("somebody looked at another column")
    {
        rig.playStepByStep(4);
        REQUIRE(workspace.shownPlace() == 1);
        workspace.showPlace(0);
        steps = 1;
        expected = 0;
    }
    rig.change();
    rig.playStepByStep(steps);
    REQUIRE(rig.app.heard.heardInBackground().position.place == heardThen);
    rig.change();
    CHECK(workspace.shownPlace() == expected);
}

TEST_CASE("with Reverse on, Play takes over with the pattern on screen, also from step 1 of the other song")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.setReverse(Reverse::notes);
    workspace.togglePlay();
    rig.playStepByStep(3);
    rig.change();
    rig.run(1000);
    REQUIRE(workspace.playhead().step == 0);
    REQUIRE(workspace.shownPlace() == 0);
    workspace.togglePlay();
    rig.runSteps(1);
    CHECK(workspace.isPlaying());
    CHECK(workspace.playhead().place == 0);
}

TEST_CASE("Play in the song in view takes over at the end of the step that is heard")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(2);
    rig.change();
    workspace.showPlace(1);
    bool fromStart = false;
    SUBCASE("without From start") {}
    SUBCASE("with From start") { fromStart = true; }
    rig.app.toggles.set(Toggle::playFromPatternStart, fromStart);
    const Ear ear(workspace);
    rig.run(1000);
    REQUIRE(workspace.playhead().step == 2);
    workspace.togglePlay();
    CHECK(workspace.isPlaying());
    CHECK(workspace.isPlayingInBackground());
    rig.run(4000);
    CHECK(workspace.isPlaying());
    CHECK(workspace.isPlayingInBackground());
    CHECK(workspace.playhead() == PlayPosition{1, 2});
    const int modeChanges = ear.modeChanges;
    rig.run(2000);
    CHECK(workspace.isPlaying());
    CHECK_FALSE(workspace.isPlayingInBackground());
    CHECK(ear.modeChanges > modeChanges);
    CHECK(workspace.playhead() == PlayPosition{1, 3});
    CHECK(rig.app.engine.playheadInBackground().state == PlayState::stopped);

    rig.playStepByStep(1); // From its last step to its first column.
    CHECK(workspace.playhead() == PlayPosition{0, 0});
    rig.change();
    CHECK_FALSE(workspace.isPlaying());
    CHECK(workspace.isPlayingInBackground());
    CHECK(workspace.shownPlace() == 0);
}

TEST_CASE("Play again before the step has ended takes it back, and the other song goes on")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(1);
    rig.run(1000);
    rig.change();
    workspace.togglePlay();
    rig.run(1000);
    workspace.togglePlay();
    CHECK_FALSE(workspace.isPlaying());
    rig.playStepByStep(2);
    CHECK_FALSE(workspace.isPlaying());
    CHECK(workspace.isPlayingInBackground());
    CHECK(workspace.playhead().step == 3);
}

TEST_CASE("a song that is stopped in the background waits where it was heard last")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(2);
    rig.run(100);
    workspace.stopInBackground(); // There is nothing.
    rig.run(100);
    REQUIRE(workspace.isPlaying());
    rig.change();
    workspace.stopInBackground();
    rig.playStepByStep(2);
    CHECK_FALSE(workspace.isPlaying());
    CHECK_FALSE(workspace.isPlayingInBackground());
    CHECK(workspace.playhead().step == 2);
    rig.change();
    CHECK_FALSE(workspace.isPlaying());
    CHECK(workspace.playhead() == PlayPosition{0, 2});
}

TEST_CASE("another song takes the place of the one that waits, as if it had been opened there")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    const Seen opened(workspace);
    REQUIRE(workspace.change(setTempo(Tempo{151})));
    workspace.selectInOrder(1, 2);
    workspace.setLooping(true);
    workspace.showSide(PatternSide::automation);
    bool isPlaying = false;
    SUBCASE("while nothing plays") {}
    SUBCASE("while the one that waits plays")
    {
        isPlaying = true;
        workspace.showSide(PatternSide::notes);
        workspace.togglePlay();
        rig.playStepByStep(2);
    }
    rig.change();
    REQUIRE(workspace.isPlayingInBackground() == isPlaying);
    const Seen inView(workspace);

    REQUIRE(workspace.openAside(rig.other, songNamed("C")).ok());
    CHECK_FALSE(workspace.isPlayingInBackground());
    CHECK(rig.name() == "B");
    CHECK(Seen(workspace) == inView);
    rig.playStepByStep(2);
    CHECK_FALSE(workspace.isPlayingInBackground());

    rig.change();
    CHECK(rig.app.editor.song() == songNamed("C"));
    CHECK(Seen(workspace) == opened);
    CHECK_FALSE(workspace.isPlaying());
    CHECK_FALSE(rig.app.editor.canUndo());
    workspace.togglePlay();
    rig.playStepByStep(2);
    CHECK(workspace.isPlaying());
}

TEST_CASE("a damaged song does not take the place of the one that waits, and that one plays on")
{
    TwoSongs rig;
    rig.workspace.togglePlay();
    rig.playStepByStep(2);
    rig.change();
    Song damaged = songNamed("C");
    damaged.order.clear();
    CHECK_FALSE(rig.workspace.openAside(rig.other, damaged).ok());
    CHECK(rig.other.snapshot()->name == "A");
    CHECK(rig.workspace.isPlayingInBackground());
}

TEST_CASE("the other song goes on when there is nothing to play in the song in view")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    Song empty = songNamed("B");
    empty.order.resize(1);
    empty.patterns.at(0).at({3, 0}) = PatternBreak{};
    rig.other = SongAside(empty);
    workspace.togglePlay();
    rig.playStepByStep(1);
    rig.change();
    const Ear ear(workspace);
    workspace.togglePlay();
    CHECK(ear.message.startsWith("Nothing to play."));
    rig.playStepByStep(2);
    CHECK_FALSE(workspace.isPlaying());
    CHECK(workspace.isPlayingInBackground());
}

TEST_CASE("another song can be opened and changed while one plays in the background")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(1);
    rig.change();
    REQUIRE(workspace.openSong(songNamed("C")).ok());
    workspace.setLooping(true);
    workspace.setGroup(PlaceRange{1, 1});
    rig.playStepByStep(5);
    CHECK(workspace.isPlayingInBackground());
    CHECK(rig.app.heard.heardInBackground().position == PlayPosition{1, 1});
    rig.change();
    CHECK(rig.name() == "A");
    CHECK(workspace.isPlaying());
    CHECK_FALSE(workspace.isLooping());
}

TEST_CASE("Loop repeats a part of its own song only, also in the background")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    SUBCASE("a group") { workspace.setGroup(PlaceRange{1, 1}); }
    SUBCASE("the column in view") { workspace.showPlace(1); }
    workspace.setLooping(true);
    workspace.togglePlay();
    rig.playStepByStep(1);
    rig.change();
    for (int step = 0; step < 9; ++step) {
        rig.playStepByStep(1);
        CHECK(rig.app.heard.heardInBackground().position.place == 1);
    }
    workspace.togglePlay();
    std::string places;
    for (int step = 0; step < 9; ++step) {
        rig.playStepByStep(1);
        places += std::to_string(workspace.playhead().place.value_or(-1));
    }
    CHECK(places == "001111000"); // It has begun with step 3.
}

TEST_CASE("a wheel that still turns goes to its column before the other song comes into view")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(1);
    workspace.turnTo(1);
    rig.change();
    rig.playStepByStep(1);
    CHECK(rig.app.heard.heardInBackground().position == PlayPosition{1, 1});
    rig.playStepByStep(3); // It does not stay in that column.
    CHECK(rig.app.heard.heardInBackground().position.place == 0);
    rig.waitForTimers();
    CHECK(workspace.shownPlace() == 0);
}

TEST_CASE("keys that are held write their chord into the song where they went down, and nothing sounds on")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.select(SlotRect::single({4, 8}));
    const Press low = workspace.pressKey(Pitch{50});
    const Press high = workspace.pressKey(Pitch{54});
    rig.runSteps(1);
    rig.change();
    CHECK_FALSE(workspace.hasHeldNoteOwners());
    CHECK_FALSE(workspace.hasOpenUndoGroup());
    workspace.letGo(low);
    workspace.letGo(high);
    CHECK(rig.app.editor.song() == songNamed("B"));
    rig.playStepByStep(2);
    CHECK(rig.run(4 * Rig::framesPerStep) < silent);

    rig.change();
    REQUIRE((rig.noteAt(4, 8) && rig.noteAt(5, 8)));
    workspace.undo();
    CHECK(rig.app.editor.song() == songNamed("A"));
}

TEST_CASE("what a slider does before the switch and after its next press is a step of its own in each song")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    const juce::Component slider;
    REQUIRE(workspace.change(setTempo(Tempo{97}), &slider));
    rig.change();
    CHECK_FALSE(workspace.isHeld(&slider));
    workspace.letGoOfSlider(&slider); // The hand goes up only now.
    REQUIRE(workspace.change(setTempo(Tempo{98}), &slider));
    workspace.letGoOfSlider(&slider);
    workspace.undo();
    CHECK(rig.app.editor.song() == songNamed("B"));
    rig.change();
    CHECK(rig.app.editor.song().tempo == Tempo{97});
    workspace.undo();
    CHECK(rig.app.editor.song() == songNamed("A"));
}

TEST_CASE("what is half done, armed or dragged ends with the other song")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    const ControlName cutoff = *ControlName::from("instrument.1.cutoff");
    SUBCASE("Select")
    {
        workspace.pressSelect();
        rig.change();
        CHECK_FALSE(workspace.isHalfDone());
    }
    SUBCASE("Clone")
    {
        workspace.pressClone();
        REQUIRE(workspace.isCloning());
        rig.change();
        CHECK_FALSE(workspace.isHalfDone());
    }
    SUBCASE("slots that are carried")
    {
        workspace.select(SlotRect::spanning({0, 0}, {0, 3}));
        workspace.carrySelection({0, 1});
        REQUIRE(workspace.isCarrying());
        rig.change();
        CHECK_FALSE(workspace.isCarrying());
        CHECK(rig.app.editor.song() == songNamed("B"));
        rig.change();
        CHECK_FALSE(rig.noteAt(0, 0));
        CHECK(rig.noteAt(0, 4));
        workspace.undo();
        CHECK(rig.app.editor.song() == songNamed("A"));
    }
    SUBCASE("an armed automation note")
    {
        workspace.showSide(PatternSide::automation);
        workspace.putAutomationNote({0, 2});
        workspace.setArmed(true);
        REQUIRE(workspace.moveControl(cutoff, 400.0));
        const int armings = workspace.armings();
        rig.change();
        CHECK_FALSE(workspace.isArmed());
        CHECK(workspace.armings() != armings);
        CHECK(&workspace.songOnControls() == &rig.app.editor.song());
        rig.change();
        CHECK_FALSE(workspace.isArmed());
        CHECK(workspace.shownAutomation().at({0, 2}).changes.size() == 1);
    }
    SUBCASE("a note that a drag would erase")
    {
        workspace.setDragging(true);
        workspace.tryErasing(SlotRect::spanning({0, 0}, {0, 3}));
        rig.change();
        rig.change();
        rig.deliverChanges();
        workspace.togglePlay();
        rig.app.engine.takeLevels();
        rig.runSteps(1);
        CHECK(rig.app.engine.takeLevels().tracks.at(0) > 0.01f);
    }
}

TEST_CASE("a drag that has not ended is not heard any more when its song goes on in the background")
{
    const auto soundAfterSwitch = [](const std::function<void(Workspace&)>& drag) {
        TwoSongs rig;
        rig.workspace.setDragging(true);
        drag(rig.workspace);
        rig.workspace.togglePlay();
        rig.change();
        rig.runSteps(2); // What the drag has sounded by itself is over then.
        rig.run(3000);
        std::vector<float> left(2 * Rig::framesPerStep), right(left.size());
        rig.app.engine.process(left.data(), right.data(), static_cast<int>(left.size()));
        return left;
    };
    const auto greatest = [](const std::vector<float>& sound, const std::vector<float>& other) {
        float most = 0;
        for (std::size_t frame = 0; frame < sound.size(); ++frame)
            most = std::max(most, std::abs(sound[frame] - other[frame]));
        return most;
    };
    const auto expected = soundAfterSwitch([](Workspace&) {});
    REQUIRE(greatest(expected, std::vector<float>(expected.size())) > 0.01f);
    const auto erasing = [](Workspace& workspace) { workspace.tryErasing(SlotRect::spanning({0, 0}, {0, 3})); };
    CHECK(greatest(expected, soundAfterSwitch(erasing)) < silent);
    const auto movingUp = [](Workspace& workspace) { workspace.tryPitches({{{0, 3}, Pitch{75}}}, std::nullopt); };
    CHECK(greatest(expected, soundAfterSwitch(movingUp)) < silent);
}

TEST_CASE("Stop in the song that is still heard ends both, before and after the other one takes over")
{
    for (const bool isOver : {false, true}) {
        for (const bool playsAgain : {false, true}) {
            CAPTURE(isOver);
            CAPTURE(playsAgain);
            TwoSongs rig;
            Workspace& workspace = rig.workspace;
            rig.app.toggles.set(Toggle::playFromPatternStart, true);
            workspace.togglePlay();
            rig.playStepByStep(2);
            rig.run(1000);
            rig.change();
            workspace.togglePlay();
            rig.change();
            if (isOver)
                rig.process(5500); // The sound is still on its way to the ears.
            const PlayState other = isOver ? PlayState::playing : PlayState::stopped;
            REQUIRE(rig.app.engine.playheadInBackground().state == other);
            REQUIRE(workspace.isPlaying());
            REQUIRE_FALSE(workspace.isPlayingInBackground()); // Because this one is still heard.
            workspace.togglePlay();
            CHECK_FALSE(workspace.isPlaying());
            CHECK_FALSE(workspace.isPlayingInBackground()); // At once, and not only when the ears have got there.
            if (playsAgain)
                workspace.togglePlay(); // A new Play, so From start counts.
            rig.run(100);
            CHECK(workspace.isPlaying() == playsAgain);
            CHECK(workspace.playhead() == PlayPosition{0, playsAgain ? 0 : 2});
            rig.playStepByStep(2);
            CHECK_FALSE(workspace.isPlayingInBackground());
            CHECK(rig.app.engine.playheadInBackground().state == PlayState::stopped);
            CHECK((rig.run(4 * Rig::framesPerStep) > silent) == playsAgain);
        }
    }
}

TEST_CASE("Stop in the song that has taken over leaves nothing playing, and Stop of its waiting Play only that one")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(1);
    rig.change();
    workspace.togglePlay();
    bool otherGoesOn = false;
    SUBCASE("before the takeover") { otherGoesOn = true; }
    SUBCASE("after it") { rig.playStepByStep(2); }
    workspace.togglePlay();
    rig.playStepByStep(1);
    CHECK_FALSE(workspace.isPlaying());
    CHECK(workspace.isPlayingInBackground() == otherGoesOn);
}

TEST_CASE("a key that goes up while the engine has no room for it ends in its own song, and none in the other one")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.setWriting(false); // So that the cursor stays, and both keys sound on one track.
    workspace.select(SlotRect::single({4, 8}));
    workspace.pressKey(Pitch{50});
    rig.run(1000);
    rig.fillQueue();
    rig.change();
    rig.run(1000); // Now there is room again.
    const Press inOther = workspace.pressKey(Pitch{50});
    rig.waitForTimers();
    rig.runSteps(4);
    rig.app.engine.takeLevels();
    rig.runSteps(1);
    CHECK(rig.app.engine.takeLevels().tracks.at(4) > 0.01f);
    workspace.letGo(inOther);
    rig.runSteps(4);
    CHECK(rig.run(Rig::framesPerStep) < silent);
}

TEST_CASE("a key that goes up while the engine has no room for it also ends when its song is back before there is any")
{
    TwoSongs rig;
    rig.workspace.setWriting(false);
    rig.workspace.select(SlotRect::single({4, 8}));
    rig.workspace.pressKey(Pitch{50});
    rig.run(1000);
    rig.fillQueue();
    rig.change();
    rig.change();
    rig.run(1000);
    rig.waitForTimers();
    rig.runSteps(4);
    CHECK(rig.run(Rig::framesPerStep) < silent);
}

TEST_CASE("opening a song ends only the song in view, before and after the other one has taken over from it")
{
    for (const bool isOver : {false, true}) {
        CAPTURE(isOver);
        TwoSongs rig;
        Workspace& workspace = rig.workspace;
        workspace.togglePlay();
        rig.playStepByStep(2);
        rig.run(1000);
        rig.change();
        workspace.togglePlay();
        rig.change();
        rig.process(isOver ? 5500 : 100);
        REQUIRE((rig.app.engine.playheadInBackground().state == PlayState::playing) == isOver);
        REQUIRE(workspace.isPlaying());
        REQUIRE(workspace.openSong(emptySong("C")).ok());
        rig.deliverChanges();
        for (int step = 0; step < 3; ++step) {
            CHECK_FALSE(workspace.isPlaying());
            CHECK(workspace.isPlayingInBackground());
            rig.playStepByStep(1);
        }
        CHECK(rig.app.engine.playhead().state == PlayState::stopped);
        CHECK(rig.app.engine.playheadInBackground().state == PlayState::playing);
        CHECK(rig.run(4 * Rig::framesPerStep) > silent);
    }
}

TEST_CASE("Stop for both songs also ends the loop that a copy by right click has kept in the other one")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(2);
    rig.run(1000);
    rig.change();
    workspace.setLooping(true);
    workspace.togglePlay();
    const OrderSlot source{0, 0}, copy{1, 3};
    REQUIRE(workspace.change(copyPatternTo(source, copy, CopyOfPattern::withNewNumber)));
    workspace.selectRightClickCopy(copy, source);
    REQUIRE(workspace.keepsPlayingSectionInView());
    rig.change();
    REQUIRE(workspace.isPlaying());
    workspace.togglePlay();
    rig.change();
    CHECK_FALSE(workspace.isPlaying());
    CHECK_FALSE(workspace.keepsPlayingSectionInView());
}

TEST_CASE("the playhead of the song in the background is at once in the column that comes into view")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.togglePlay();
    rig.playStepByStep(2);
    rig.run(100);
    rig.change();
    workspace.showPlace(1);
    CHECK(workspace.isPlayheadShown());
    CHECK(workspace.playhead() == PlayPosition{1, 2});
    REQUIRE(workspace.change(removeFromOrder(1)));
    rig.deliverChanges();
    REQUIRE(workspace.shownPlace() == 0);
    CHECK(workspace.isPlayheadShown());
    CHECK(workspace.playhead() == PlayPosition{0, 2});
}

TEST_CASE("an edit of the order that the screen has not heard of yet still moves the group and the column in view")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.showPlace(1);
    workspace.setGroup(PlaceRange{1, 1});
    REQUIRE(rig.app.editor.apply(insertInOrder(0, Column::with(PatternId{1}))).ok());
    rig.change();
    CHECK_FALSE(workspace.group());
    rig.change();
    CHECK(workspace.group() == PlaceRange{2, 2});
}

TEST_CASE("both songs can paste what was copied in one of them")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    workspace.select(SlotRect::single({0, 1}));
    workspace.copy();
    rig.change();
    workspace.select(SlotRect::single({6, 3}));
    workspace.paste();
    const Note* pasted = rig.noteAt(6, 3);
    REQUIRE(pasted);
    CHECK(pasted->pitch == Pitch{61});
}

TEST_CASE("a note that moves effects, also of Master, goes into the other song as it is, and Undo takes it out there")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    const SlotPosition slot{1, 2};
    const AutomationNote note{.changes = {{"effect.4.eq.band.2.frequency", 300.0},
                                          {"effect.4.eq.band.2.q", 2.5},
                                          {"master.effect.4.eq.band.2.q", 1.5},
                                          {"master.effect.1.maximizer.on", std::string{"off"}}},
                              .glide = true};
    workspace.showSide(PatternSide::automation);
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, note)));
    workspace.tapSlot(slot);
    workspace.copy();
    rig.change();
    workspace.showSide(PatternSide::automation);
    const Song before = rig.app.editor.song();
    REQUIRE(workspace.shownAutomation().empty());
    workspace.paste();
    REQUIRE(workspace.shownAutomation().contains(slot));
    CHECK(workspace.shownAutomation().at(slot) == note);
    workspace.undo();
    CHECK(rig.app.editor.song() == before);
    rig.change();
    CHECK(workspace.shownAutomation().at(slot) == note);
}

TEST_CASE("the first paste in the other song lands where the copy was taken, wherever the cursor stands")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    rig.other = SongAside(emptySong("B"));
    workspace.tapSlot({0, 3});
    int track = 0;
    SUBCASE("a track")
    {
        workspace.selectTrack();
        workspace.copy();
        rig.change();
    }
    SUBCASE("a track, into a pattern of another row")
    {
        workspace.selectTrack();
        workspace.copy();
        rig.change();
        workspace.goToSlot({0, 2});
        track = 2 * tracksInPattern;
    }
    SUBCASE("all rows, with a pattern of another row selected there")
    {
        workspace.selectAll();
        workspace.copy();
        rig.change();
        workspace.goToSlot({0, 2});
    }
    SUBCASE("after a recording has moved the cursor")
    {
        workspace.selectTrack();
        workspace.copy();
        workspace.setRecordOn(true);
        workspace.togglePlay();
        rig.playStepByStep(2);
        REQUIRE(workspace.cursor() == SlotPosition{0, 1});
        rig.change();
    }
    workspace.paste();
    for (int step = 0; step < 4; ++step) {
        CAPTURE(step);
        const Note* pasted = rig.noteAt(track, step);
        REQUIRE(pasted);
        CHECK(pasted->pitch == Pitch{60 + step});
    }
}

TEST_CASE("a paste goes to the cursor after the first one, once the person has moved it, and without another song")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    rig.other = SongAside(emptySong("B"));
    workspace.tapSlot({0, 3});
    SlotPosition expected{2, 5};
    SUBCASE("moved before the switch")
    {
        workspace.selectTrack();
        workspace.copy();
        workspace.tapSlot(expected);
        rig.change();
    }
    SUBCASE("moved after it")
    {
        workspace.selectTrack();
        workspace.copy();
        rig.change();
        workspace.select(SlotRect::single(expected));
    }
    SUBCASE("pasted already")
    {
        workspace.select(SlotRect::spanning({0, 0}, {0, 3}));
        workspace.copy();
        rig.change();
        workspace.paste();
        expected = {0, 4};
    }
    SUBCASE("moved after it and back again")
    {
        workspace.selectTrack();
        workspace.copy();
        rig.change();
        workspace.tapSlot(expected);
        expected = {0, 3};
        workspace.tapSlot(expected);
    }
    SUBCASE("tapped where a recording had left it")
    {
        workspace.selectTrack();
        workspace.copy();
        workspace.setRecordOn(true);
        workspace.togglePlay();
        rig.playStepByStep(2);
        rig.change();
        expected = {0, 1};
        REQUIRE(workspace.cursor() == expected);
        workspace.tapSlot(expected);
    }
    SUBCASE("in a song that is opened there, after a copy from another row")
    {
        workspace.tapSlot({tracksInPattern, 3});
        workspace.selectTrack();
        workspace.copy();
        rig.change();
        REQUIRE(workspace.openSong(emptySong("C")).ok());
        rig.deliverChanges();
        expected = {0, 0};
    }
    SUBCASE("in the same song")
    {
        workspace.selectTrack();
        workspace.copy();
        workspace.showPlace(1);
        expected = {0, 3};
    }
    workspace.paste();
    for (int step = 0; step < 4; ++step) {
        CAPTURE(step);
        const Note* pasted = rig.noteAt(expected.track, expected.step + step);
        REQUIRE(pasted);
        CHECK(pasted->pitch == Pitch{60 + step});
    }
}

TEST_CASE("the notes and the automation notes of a place both land there in the other song")
{
    TwoSongs rig;
    Workspace& workspace = rig.workspace;
    rig.other = SongAside(emptySong("B"));
    workspace.tapSlot({0, 1});
    workspace.copy();
    workspace.showSide(PatternSide::automation);
    workspace.putAutomationNote({0, 1});
    workspace.copy();
    rig.change();
    workspace.paste();
    CHECK(rig.noteAt(0, 1));
    REQUIRE(workspace.cursor() == SlotPosition{0, 2});
    workspace.showSide(PatternSide::automation);
    workspace.paste();
    CHECK(workspace.shownAutomation().contains({0, 1}));
}
