// Tapping places in the playing order, groups of them, and what Loop repeats.

#include "SinglePatterns.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int stepsInPattern = 4;
constexpr float silent = 0.0001f;

/// Four places. Each plays a pattern of its own, 1 to 4, with four steps.
struct FourPlaces : Rig {
    FourPlaces()
    {
        Song song = makeNewSong();
        song.patterns.clear();
        song.order.clear();
        for (const std::uint32_t number : {1u, 2u, 3u, 4u}) {
            song.patterns.push_back({.id = PatternId{number}});
            song.patterns.back().at({2, stepsInPattern}) = PatternBreak{};
            song.order.push_back(Column::with(song.patterns.back().id));
        }
        REQUIRE(workspace.openSong(song).ok());
        deliverChanges();
    }

    void play()
    {
        workspace.togglePlay();
        run(100);
    }

    PlayPosition heard() const { return workspace.playhead(); }
    int place() const { return heard().place.value_or(-1); }

    /// The places that play from now on, one for each time a pattern begins.
    std::vector<int> nextPlaces(std::size_t count)
    {
        std::vector<int> begun;
        for (std::size_t step = 0; step < (count + 1) * stepsInPattern && begun.size() < count; ++step) {
            runSteps(1);
            if (heard().step == 0)
                begun.push_back(place());
        }
        return begun;
    }

    Workspace& workspace = app.workspace;
};

using Range = std::optional<PlaceRange>;

} // namespace

TEST_CASE("with loop on, the position on screen repeats and not the pattern that plays")
{
    FourPlaces song;
    song.workspace.setLooping(true);
    song.play();
    CHECK(song.nextPlaces(2) == std::vector{0, 0});

    song.runSteps(1);
    song.workspace.showPlace(2);
    CHECK(song.workspace.loopedPlaces() == Range({2, 2}));
    song.runSteps(1);
    CHECK(song.place() == 0); // It goes on to its end.
    CHECK(song.nextPlaces(3) == std::vector{2, 2, 2});
    CHECK(song.workspace.isPlayheadShown());

    song.workspace.setLooping(false);
    CHECK_FALSE(song.workspace.loopedPlaces());
    CHECK(song.nextPlaces(3) == std::vector{3, 0, 1});
}

TEST_CASE("with loop on, a position that an edit brings to the screen repeats")
{
    FourPlaces song;
    song.workspace.setLooping(true);
    song.play();
    song.addPlace(1, PatternId{4});
    song.workspace.showPlace(1);
    CHECK(song.nextPlaces(2) == std::vector{1, 1});
    CHECK(heardId(song) == PatternId{4});

    song.removePlace(1); // The position after it moves up.
    CHECK(shownId(song) == PatternId{2});
    CHECK(song.nextPlaces(2) == std::vector{1, 1});
    CHECK(heardId(song) == PatternId{2});
}

TEST_CASE("when loop is pressed too late for the pattern on screen, that pattern still comes back and repeats")
{
    FourPlaces song;
    song.play();
    song.process(stepsInPattern * Rig::framesPerStep); // The engine is in the next pattern, but nobody has heard it.
    CHECK(song.workspace.shownPlace() == 0);
    song.workspace.setLooping(true);
    song.runSteps(1);
    CHECK(song.place() == 1);
    CHECK(song.workspace.shownPlace() == 0);
    CHECK_FALSE(song.workspace.isPlayheadShown());
    CHECK(song.nextPlaces(3) == std::vector{0, 0, 0});
}

TEST_CASE("a tap on a position while playing goes there when the step ends, and keeps its step")
{
    FourPlaces song;
    song.play();
    song.runSteps(1);
    song.workspace.goToPlace(2);
    CHECK(shownId(song) == PatternId{3});
    song.run(100);
    CHECK(song.heard() == PlayPosition{0, 1});
    CHECK(song.workspace.shownPlace() == 2);
    song.runSteps(1);
    CHECK(song.heard() == PlayPosition{2, 2});
    CHECK(song.nextPlaces(2) == std::vector{3, 0});
}

TEST_CASE("the screen does not flip to a pattern that playback leaves again at once")
{
    FourPlaces song;
    song.play();
    song.runSteps(stepsInPattern - 1);
    song.process(Rig::framesPerStep); // Pattern 2 begins, and the screen has yet to hear of it.
    song.workspace.goToPlace(3);
    const Ear ear(song.workspace);
    song.run(100);
    CHECK(song.place() == 1);
    song.runSteps(1);
    CHECK(song.heard() == PlayPosition{3, 1});
    CHECK(ear.patternChanges == 0);
    CHECK(song.workspace.shownPlace() == 3);
}

TEST_CASE("a tap on a position while stopped shows it, and play starts there")
{
    FourPlaces song;
    song.workspace.goToPlace(3);
    song.runSteps(1);
    CHECK_FALSE(song.workspace.isPlaying());
    CHECK(shownId(song) == PatternId{4});
    song.play();
    CHECK(song.heard() == PlayPosition{3, 0});
}

TEST_CASE("a place that is not in the order cannot be shown or selected")
{
    FourPlaces song;
    for (const int place : {-1, 4})
        song.workspace.goToPlace(place);
    CHECK(song.workspace.shownPlace() == 0);
    for (const PlaceRange range : {PlaceRange{-1, 1}, PlaceRange{2, 4}, PlaceRange{2, 1}})
        song.workspace.setGroup(range);
    CHECK_FALSE(song.workspace.group());
}

TEST_CASE("a position that is deleted before playback gets there is not played, and a message says so")
{
    FourPlaces song;
    const Ear ear(song.workspace);
    song.play();
    song.workspace.goToPlace(2);
    song.removePlace(2);
    song.runSteps(1);
    song.runSteps(1);
    CHECK(song.place() == 0);
    CHECK(song.workspace.isPlaying());
    CHECK(ear.message.contains("no longer in the song"));
}

TEST_CASE("when the position is deleted just after play, nothing starts and a message says so")
{
    FourPlaces song;
    song.workspace.goToPlace(3);
    const Ear ear(song.workspace);
    song.workspace.togglePlay();
    song.removePlace(3);
    song.run(100);
    CHECK_FALSE(song.workspace.isPlaying());
    CHECK(ear.message.contains("no longer in the song"));
}

TEST_CASE("a tap past a pattern break moves the cursor without a message")
{
    FourPlaces song;
    song.app.toggles.set(Toggle::tapMovesPlayhead, true);
    const Ear ear(song.workspace);
    song.play();
    song.workspace.tapSlot({0, stepsInPattern + 2});
    song.playStepByStep(2);
    CHECK(song.heard().step == 2);
    CHECK(ear.message.isEmpty());
}

TEST_CASE("when a pattern without steps is tapped while another one loops, playback stops and says why")
{
    FourPlaces song;
    song.workspace.showPlace(1);
    song.put(7, 0, PatternBreak{});
    song.workspace.showPlace(0);
    song.workspace.setLooping(true);
    const Ear ear(song.workspace);
    song.play();
    song.workspace.goToPlace(1);
    song.playStepByStep(2);
    CHECK_FALSE(song.workspace.isPlaying());
    CHECK(ear.message == "Nothing to play. There is a pattern break on step 1.");
}

TEST_CASE("a tap inside the group keeps it, and a tap outside ends it")
{
    FourPlaces song;
    const Ear ear(song.workspace);
    song.workspace.setGroup(PlaceRange{1, 2});
    CHECK(ear.modeChanges == 1);
    song.workspace.goToPlace(2);
    CHECK(song.workspace.group() == Range({1, 2}));
    CHECK(ear.modeChanges == 1);
    song.workspace.goToPlace(3);
    CHECK_FALSE(song.workspace.group());
    CHECK(ear.modeChanges == 2);
}

TEST_CASE("listeners hear once when a tap changes only what DELETE takes out")
{
    FourPlaces song;
    song.workspace.selectByTap(0, 1);
    song.workspace.setGroup(PlaceRange{1, 2});
    CHECK(song.workspace.groupToDelete() == Range({1, 2}));
    const Ear ear(song.workspace);
    song.workspace.selectByTap(0, 1); // Selected already.
    CHECK_FALSE(song.workspace.groupToDelete());
    CHECK(song.workspace.group() == Range({1, 2}));
    CHECK(ear.modeChanges == 1);
    song.workspace.selectByTap(0, 1);
    CHECK(ear.modeChanges == 1);
}

TEST_CASE("when listeners hear of another place, what DELETE takes out is right already")
{
    struct Watcher final : Workspace::Listener {
        explicit Watcher(Workspace& workspaceToHear) : workspace(workspaceToHear) { workspace.addListener(this); }
        ~Watcher() override { workspace.removeListener(this); }
        void shownPlaceChanged() override { seen.push_back(workspace.groupToDelete()); }

        Workspace& workspace;
        std::vector<Range> seen;
    };
    FourPlaces song;
    song.workspace.setGroup(PlaceRange{1, 2});
    const Watcher watcher(song.workspace);
    song.workspace.selectByTap(3, 1);
    song.workspace.selectByTap(2, 1);
    song.workspace.selectNew(0, 1);
    CHECK(watcher.seen == std::vector<Range>{std::nullopt, Range({1, 2}), std::nullopt});
}

TEST_CASE("loop repeats the group, and starts with its first position from anywhere else")
{
    FourPlaces song;
    song.workspace.setGroup(PlaceRange{1, 2});
    CHECK_FALSE(song.workspace.loopedPlaces()); // Loop is off.
    song.workspace.setLooping(true);
    CHECK(song.workspace.loopedPlaces() == Range({1, 2}));
    song.play();
    CHECK(song.place() == 1);
    CHECK(song.workspace.shownPlace() == 1);
    CHECK(song.nextPlaces(4) == std::vector{2, 1, 2, 1});
    CHECK(song.workspace.shownPlace() == 1); // The screen follows inside the group.

    song.workspace.goToPlace(3); // Outside, so the group ends and this position repeats.
    song.runSteps(1);
    CHECK(song.place() == 3);
    CHECK(song.nextPlaces(2) == std::vector{3, 3});
}

TEST_CASE("the group that loops goes with its places through edits, undo and redo")
{
    FourPlaces song;
    song.workspace.setGroup(PlaceRange{1, 2});
    song.workspace.setLooping(true);
    song.play();
    const Ear ear(song.workspace);
    song.addPlace(0, PatternId{4});
    CHECK(song.workspace.group() == Range({2, 3}));
    CHECK(ear.modeChanges == 1);
    CHECK(song.nextPlaces(3) == std::vector{3, 2, 3});

    song.workspace.undo();
    CHECK(song.workspace.group() == Range({1, 2}));
    CHECK(song.nextPlaces(3) == std::vector{1, 2, 1});
    song.workspace.redo();
    CHECK(song.nextPlaces(3) == std::vector{3, 2, 3});

    song.addPlace(3, PatternId{1}); // Between the two.
    CHECK(song.workspace.group() == Range({2, 4}));
    CHECK(song.nextPlaces(3) == std::vector{2, 3, 4});
    song.movePlace(4, 0); // Out of the group.
    CHECK(song.workspace.group() == Range({3, 4}));
    CHECK(song.nextPlaces(3) == std::vector{3, 4, 3});
}

TEST_CASE("the group that loops has a deleted place again after undo")
{
    FourPlaces song;
    song.workspace.setGroup(PlaceRange{1, 2});
    song.workspace.setLooping(true);
    song.play();
    song.removePlace(1);
    REQUIRE(song.workspace.group() == Range({1, 1}));
    REQUIRE(song.nextPlaces(2) == std::vector{1, 1});
    const Ear ear(song.workspace);
    song.workspace.undo();
    CHECK(song.workspace.group() == Range({1, 2}));
    CHECK(song.workspace.loopedPlaces() == Range({1, 2}));
    CHECK(ear.modeChanges == 1);
    CHECK(song.nextPlaces(3) == std::vector{1, 2, 1});
}

TEST_CASE("while another place plays, undo shows the last place that comes back")
{
    FourPlaces song;
    song.play();
    song.workspace.showPlace(3);
    song.removePlace(3);
    REQUIRE(song.workspace.shownPlace() == 2);
    song.workspace.undo();
    CHECK(song.workspace.shownPlace() == 3);
    song.runSteps(1);
    CHECK(song.workspace.shownPlace() == 3);
    CHECK(song.nextPlaces(1) == std::vector{1}); // From there on, the screen follows the music again.
    CHECK(song.workspace.shownPlace() == 1);
}

TEST_CASE("when all of the group is deleted, loop goes back to the position on screen")
{
    FourPlaces song;
    song.workspace.setGroup(PlaceRange{1, 1});
    song.workspace.setLooping(true);
    song.play();
    song.workspace.showPlace(3);
    song.removePlace(1);
    CHECK_FALSE(song.workspace.group());
    CHECK(song.workspace.loopedPlaces() == Range({2, 2}));
    CHECK(song.nextPlaces(2) == std::vector{2, 2});
    CHECK(heardId(song) == PatternId{4});
}

TEST_CASE("back to start plays the first position once, and then the group that loops")
{
    FourPlaces song;
    song.workspace.setGroup(PlaceRange{2, 3});
    song.workspace.setLooping(true);
    song.play();
    song.workspace.backToStart();
    song.runSteps(1);
    CHECK(song.heard() == PlayPosition{0, 0});
    CHECK(song.workspace.group() == Range({2, 3}));
    CHECK(song.nextPlaces(3) == std::vector{2, 3, 2});
}

TEST_CASE("opening a song ends the group and keeps loop")
{
    FourPlaces song;
    song.workspace.setGroup(PlaceRange{1, 2});
    song.workspace.setLooping(true);
    openTwoPatterns(song);
    CHECK_FALSE(song.workspace.group());
    CHECK(song.workspace.isLooping());
    CHECK(song.workspace.loopedPlaces() == Range({0, 0}));
}

TEST_CASE("what loop repeats reaches the engine later when it had no room")
{
    FourPlaces song;
    song.workspace.setLooping(true);
    song.play();
    song.fillQueue();
    song.workspace.showPlace(2);
    CHECK(song.nextPlaces(3) == std::vector{2, 2, 2});
}

TEST_CASE("a held note goes on when a tap on a position moves playback")
{
    FourPlaces song;
    song.workspace.setWriting(false);
    song.play();
    const Press key = song.workspace.pressKey(Pitch(60));
    song.workspace.goToPlace(2);
    song.playStepByStep(3);
    CHECK(song.run(100) > silent);
    song.workspace.letGo(key);
    song.runSteps(1);
    CHECK(song.run(100) < silent);
}
