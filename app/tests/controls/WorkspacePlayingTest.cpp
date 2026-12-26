#include "SinglePatterns.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr PatternId first{1};
constexpr PatternId second{2};
constexpr float silent = 0.0001f;

/// Lets sound out and returns it, with the screen refresh that a sound card callback is followed by.
std::vector<float> render(Rig& rig, int frames)
{
    std::vector<float> left(static_cast<std::size_t>(frames));
    std::vector<float> right(left.size());
    rig.app.engine.process(left.data(), right.data(), frames);
    rig.model.refreshHeardPlayhead();
    return left;
}

bool haveSameSamples(const std::vector<float>& one, const std::vector<float>& other)
{
    return one == other;
}

float loudestOf(const std::vector<float>& sound, int from = 0)
{
    float loudest = 0;
    for (int frame = from; frame < static_cast<int>(sound.size()); ++frame)
        loudest = std::max(loudest, std::abs(sound[static_cast<std::size_t>(frame)]));
    return loudest;
}

/// A jump waits until the step that plays has ended.
void finishStep(Rig& rig, int framesPlayed)
{
    const int step = rig.app.workspace.playhead().step;
    CHECK(loudestOf(render(rig, Rig::framesPerStep - framesPlayed)) > 0.01f);
    CHECK(rig.app.workspace.playhead().step == step);
}

/// A square wave crosses zero twice a cycle, so this tells a gliding voice from a new one at its target.
double hertzOf(const std::vector<float>& sound, int from, int to)
{
    int crossings = 0;
    for (int frame = from + 1; frame < to; ++frame)
        if ((sound[static_cast<std::size_t>(frame - 1)] < 0.0f) != (sound[static_cast<std::size_t>(frame)] < 0.0f))
            ++crossings;
    return crossings * Rig::sampleRate / (2.0 * (to - from));
}
} // namespace

TEST_CASE("play starts at the beginning of the pattern on screen, and stop keeps the place")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.togglePlay();
    CHECK(workspace.isPlaying());
    rig.runSteps(5);
    rig.run(100);
    CHECK(workspace.playhead().step == 5);
    workspace.togglePlay();
    CHECK_FALSE(workspace.isPlaying());
    rig.runSteps(3);
    CHECK(workspace.playhead().step == 5);

    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.playhead().step == 0);
}

TEST_CASE("with the toggle off, play carries on from the step where it stopped")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::playFromPatternStart, false);
    workspace.togglePlay();
    rig.runSteps(5);
    rig.run(100);
    workspace.togglePlay();
    rig.run(100);
    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.playhead().step == 5);
}

TEST_CASE("play starts at step 1 when a break was put before the place where it stopped")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::playFromPatternStart, false);
    workspace.togglePlay();
    rig.runSteps(5);
    rig.run(100);
    workspace.togglePlay();
    rig.run(100);
    rig.put(7, 3, PatternBreak{});
    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.playhead().step == 0);
}

TEST_CASE("no place plays when the one that should is deleted after Play, before anything is heard")
{
    for (const int place : {0, 1}) {
        CAPTURE(place);
        Rig rig;
        Workspace& workspace = rig.app.workspace;
        openTwoPatterns(rig);
        workspace.showPlace(place);
        workspace.togglePlay();
        REQUIRE(workspace.playhead().place == place);
        REQUIRE(rig.app.editor.apply(removeFromOrder(place)).ok());
        CHECK(workspace.isPlaying());
        CHECK_FALSE(workspace.playhead().place);
        rig.deliverChanges();
        CHECK_FALSE(workspace.playhead().place);

        REQUIRE(rig.app.editor.undo());
        rig.deliverChanges();
        CHECK(workspace.playhead().place == place);
    }
}

TEST_CASE("back to start goes to the first pattern, also while playing")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    workspace.showPlace(1);
    workspace.togglePlay();
    rig.runSteps(3);
    CHECK(heardId(rig) == second);
    workspace.backToStart();
    CHECK(shownId(rig) == first);
    rig.runSteps(1);
    CHECK(workspace.isPlaying());
    CHECK(shownId(rig) == first);
    CHECK(workspace.playhead() == PlayPosition{0, 0});
}

TEST_CASE("back to start while playing does not cut off a key that is held")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    workspace.setWriting(false);
    workspace.showPlace(1);
    workspace.togglePlay();
    rig.runSteps(3);
    const Press key = workspace.pressKey(Pitch(60));
    CHECK(rig.run(1000) > silent);
    workspace.backToStart();
    for (int step = 0; step < 4; ++step) {
        rig.runSteps(1);
        CHECK(rig.run(100) > silent);
    }
    CHECK(heardId(rig) == first);
    workspace.letGo(key);
    rig.runSteps(1);
    CHECK(rig.run(100) < silent);
}

TEST_CASE("back to start while playing skips a first pattern without steps")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    rig.put(0, 0, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(5);
    rig.run(100);
    workspace.backToStart();
    rig.runSteps(1);
    CHECK(workspace.playhead() == PlayPosition{1, 0});
    CHECK(shownId(rig) == second);
}

TEST_CASE("back to start while playing lets a voice carry on")
{
    SUBCASE("onto a glide note the playing voice slides to it")
    {
        Rig rig;
        rig.put(0, 0, Note{.pitch = Pitch{72}, .glide = true});
        rig.put(0, 5, Note{.pitch = Pitch{48}});
        Workspace& workspace = rig.app.workspace;
        workspace.togglePlay();
        rig.runSteps(5);
        rig.run(500);
        REQUIRE(workspace.playhead().step == 5);

        workspace.backToStart();
        finishStep(rig, 500);
        const std::vector<float> sound = render(rig, Rig::framesPerStep);
        CHECK(workspace.playhead().step == 0);
        const double hertz = hertzOf(sound, 1000, 2000);
        CHECK(hertz > 150);
        CHECK(hertz < 350);
        render(rig, 1);
        CHECK(workspace.playhead().step == 1);
    }
    SUBCASE("onto an empty step the playing note goes on until its track is stopped")
    {
        Rig rig;
        rig.put(0, 3, Stop{});
        rig.put(0, 5, Note{.pitch = Pitch{48}});
        Workspace& workspace = rig.app.workspace;
        workspace.togglePlay();
        rig.runSteps(5);
        rig.run(500);
        REQUIRE(workspace.playhead().step == 5);

        workspace.backToStart();
        finishStep(rig, 500);
        for (int step = 0; step < 3; ++step) {
            CAPTURE(step);
            CHECK(loudestOf(render(rig, Rig::framesPerStep), 300) > 0.01f);
            CHECK(workspace.playhead().step == step);
        }
        CHECK(loudestOf(render(rig, Rig::framesPerStep), 5000) == 0.0f);
        CHECK(loudestOf(render(rig, Rig::framesPerStep)) == 0.0f);
    }
    SUBCASE("Play from stopped still cuts what fades")
    {
        Rig rig;
        rig.put(0, 5, Note{.pitch = Pitch{72}});
        Workspace& workspace = rig.app.workspace;
        workspace.hearSlot({0, 5});
        CHECK(loudestOf(render(rig, 1000)) > 0.01f);
        workspace.togglePlay();
        render(rig, 240 + rig.app.engine.delayFrames()); // 5 ms after the command.
        CHECK(loudestOf(render(rig, 480)) == 0.0f);
    }
}

TEST_CASE("Stop note on the tracks of a chord ends all of its notes there, also when it comes while they ring")
{
    constexpr int stopStep = 6;
    for (const int stepOfPress : {0, 3, stopStep + 1}) // The last one comes too late for this time round.
        for (const int tracks : {3, 2}) {
            CAPTURE(stepOfPress);
            CAPTURE(tracks);
            Rig rig;
            Workspace& workspace = rig.app.workspace;
            for (const int track : {0, 1, 2})
                rig.put(track, 0, Note{.pitch = Pitch{48 + 4 * track}});
            workspace.select(SlotRect::spanning({0, stopStep}, {tracks - 1, stopStep}));
            const auto endOfStep = [&] { return loudestOf(render(rig, Rig::framesPerStep), 5000); };

            workspace.togglePlay();
            for (int step = 0; step < stepOfPress; ++step)
                CHECK(endOfStep() > 0.01f);
            workspace.enterStop();
            for (int step = stepOfPress; step % stepCount != stopStep; ++step)
                CHECK(endOfStep() > 0.01f);
            for (int step = stopStep; step < stopStep + 3; ++step)
                CHECK((endOfStep() == 0.0f) == (tracks == 3)); // Without its stop, the third note rings on.

            workspace.undo();
            for (int step = stopStep + 3; step < stepCount; ++step)
                CHECK((endOfStep() == 0.0f) == (tracks == 3));
            for (int step = 0; step < stopStep + 3; ++step)
                CHECK(endOfStep() > 0.01f);
        }
}

namespace {
/// Plays three notes from step 0 on, with the slots of the first three tracks selected on another step.
struct RingingChord : Rig {
    explicit RingingChord(int selectedStep)
    {
        for (const int track : {0, 1, 2})
            put(track, 0, Note{.pitch = Pitch{48 + 4 * track}});
        app.workspace.select(SlotRect::spanning({0, selectedStep}, {2, selectedStep}));
    }
    bool ringsAtEndOfStep() { return loudestOf(render(*this, framesPerStep), 5000) > 0.0f; }
};
} // namespace

TEST_CASE("Stop note on the step that is playing ends the notes there the next time round")
{
    constexpr int stopStep = 6;
    RingingChord rig(stopStep);
    rig.app.workspace.togglePlay();
    for (int step = 0; step < stopStep; ++step)
        CHECK(rig.ringsAtEndOfStep());
    render(rig, Rig::framesPerStep / 2);
    REQUIRE(rig.app.workspace.playhead().step == stopStep);
    rig.app.workspace.enterStop();
    render(rig, Rig::framesPerStep / 2);
    for (int step = stopStep + 1; step < stepCount + stopStep; ++step)
        CHECK(rig.ringsAtEndOfStep());
    CHECK_FALSE(rig.ringsAtEndOfStep());
}

TEST_CASE("Redo brings the stops of Stop note back while the song plays")
{
    constexpr int stopStep = 4;
    RingingChord rig(stopStep);
    rig.app.workspace.togglePlay();
    CHECK(rig.ringsAtEndOfStep());
    rig.app.workspace.enterStop();
    rig.app.workspace.undo();
    CHECK(rig.ringsAtEndOfStep());
    rig.app.workspace.redo();
    for (int step = 2; step < stopStep; ++step)
        CHECK(rig.ringsAtEndOfStep());
    CHECK_FALSE(rig.ringsAtEndOfStep());
}

TEST_CASE("Stop note over an END makes the pattern that plays longer, up to the first END that is left")
{
    constexpr int stopStep = 6;
    for (const auto& [otherEnd, length] :
         {std::pair<std::optional<int>, int>{std::nullopt, stepCount}, {stopStep, stopStep}, {4, 4}, {9, 9}}) {
        CAPTURE(length);
        RingingChord rig(stopStep);
        rig.put(1, stopStep, PatternBreak{});
        if (otherEnd)
            rig.put(3, *otherEnd, PatternBreak{});
        rig.app.workspace.togglePlay();
        rig.run(Rig::framesPerStep / 2);
        rig.app.workspace.enterStop();
        int lastStep = 0;
        for (int step = 0; step < stepCount && rig.app.workspace.playhead().step >= lastStep; ++step) {
            lastStep = rig.app.workspace.playhead().step;
            rig.runSteps(1);
        }
        CHECK(lastStep + 1 == length);
    }
}

TEST_CASE("Stop note in a pattern that stands in two rows ends the notes in both")
{
    constexpr int stopStep = 3;
    for (const int tracks : {3, 2}) {
        CAPTURE(tracks);
        Rig rig;
        Pattern pattern;
        pattern.id = first;
        for (const int track : {0, 1, 2})
            pattern.at({track, 0}) = Note{.pitch = Pitch{48 + 4 * track}};
        Song song = songOf(pattern);
        song.order.at(0).at(2) = pattern.id;
        REQUIRE(rig.app.workspace.openSong(song).ok());
        rig.app.workspace.select(SlotRect::spanning({8, stopStep}, {7 + tracks, stopStep})); // The third row.
        rig.app.workspace.togglePlay();
        rig.runSteps(1);
        rig.app.workspace.enterStop();
        CHECK(std::holds_alternative<Stop>(rig.at(0, stopStep)));
        rig.runSteps(stopStep + 1);
        rig.app.engine.takeLevels();
        rig.runSteps(1);
        const auto levels = rig.app.engine.takeLevels();
        for (int track = 0; track < trackCount; ++track) {
            CAPTURE(track);
            const int inRow = track % tracksInPattern;
            const bool hasNote = inRow < 3 && (track / tracksInPattern) % 2 == 0;
            CHECK((levels.tracks.at(static_cast<std::size_t>(track)) > silent) == (hasNote && inRow >= tracks));
        }
    }
}

TEST_CASE("the screen follows the song into the next pattern, and loop stays in one")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    rig.put(0, 4, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(4);
    rig.run(100);
    CHECK(shownId(rig) == second);

    workspace.togglePlay();
    workspace.showPlace(0);
    workspace.setLooping(true);
    workspace.togglePlay();
    rig.runSteps(9);
    CHECK(shownId(rig) == first);
    CHECK(workspace.isPlayheadShown());
}

TEST_CASE("another pattern can be looked at while the song plays")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    workspace.togglePlay();
    rig.runSteps(1);
    workspace.showPlace(1);
    rig.runSteps(2);
    CHECK(shownId(rig) == second);
    CHECK_FALSE(workspace.isPlayheadShown());
}

TEST_CASE("a pattern that is looked at stays on screen when an edit moves the one that plays")
{
    for (const int steps : {0, 1, 5}) {
        for (const std::vector<PatternId>& order : {std::vector{second, first}, std::vector{second}}) {
            INFO(steps, " steps, then an order of ", order.size());
            const auto placeOfFirst = order.size() == 2 ? std::optional(1) : std::nullopt;
            Rig rig;
            Workspace& workspace = rig.app.workspace;
            openTwoPatterns(rig);
            workspace.togglePlay();
            rig.runSteps(steps);
            rig.run(100);
            workspace.showPlace(1);
            rig.setOrder(order);
            workspace.showPlace(0);
            for (int step = 0; step < 3; ++step) {
                rig.runSteps(1);
                CHECK(workspace.playhead().place == placeOfFirst);
                CHECK(shownId(rig) == second);
            }
        }
    }
}

TEST_CASE("the screen follows a pattern that comes twice in a row, also when it has one step")
{
    for (const int steps : {1, 2, 5}) {
        INFO(steps);
        Rig rig;
        openTwoPatterns(rig);
        rig.put(0, steps, PatternBreak{});
        rig.setOrder({first, first, second});
        rig.app.workspace.togglePlay();
        rig.run(100);
        CHECK(rig.app.workspace.shownPlace() == 0);
        rig.playStepByStep(steps);
        CHECK(rig.app.workspace.shownPlace() == 1);
        CHECK(rig.app.workspace.isPlayheadShown());
        rig.playStepByStep(steps);
        CHECK(shownId(rig) == second);
    }
}

TEST_CASE("the screen follows a pattern that comes twice in a row when each refresh happens to see its first step")
{
    Rig rig;
    openTwoPatterns(rig);
    rig.put(0, 2, PatternBreak{});
    rig.setOrder({first, first, second});
    REQUIRE(rig.app.editor.apply(setTempo(Tempo(240))).ok());
    REQUIRE(rig.app.editor.apply(setShuffle(Shuffle(100))).ok());
    rig.deliverChanges();
    rig.app.workspace.togglePlay();
    rig.process(2048);
    rig.run(2048);
    CHECK(rig.app.workspace.playhead() == PlayPosition{0, 0});
    rig.run(2048); // The second step was from 4500 to 5999, between two refreshes.
    CHECK(rig.app.workspace.playhead() == PlayPosition{1, 0});
    CHECK(rig.app.workspace.shownPlace() == 1);
    CHECK(rig.app.workspace.isPlayheadShown());
}

TEST_CASE("an edit that moves the first of two like patterns is not taken for the second one")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    rig.put(0, 4, PatternBreak{});
    rig.setOrder({first, first, second});
    workspace.togglePlay();
    rig.run(100);
    workspace.showPlace(2);
    rig.addPlace(0, second);
    REQUIRE(workspace.shownPlace() == 2); // The same number on screen, which is the second one by now.
    workspace.showPlace(0);
    rig.playStepByStep(3);
    CHECK(workspace.playhead() == PlayPosition{1, 3});
    CHECK(workspace.shownPlace() == 0);
    rig.runSteps(1);
    CHECK(workspace.playhead() == PlayPosition{2, 0});
    CHECK(workspace.shownPlace() == 2);
    CHECK(workspace.isPlayheadShown());
}

TEST_CASE("after undoing a change of the order, the pattern that plays is still watched")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    rig.setOrder({second, first});
    workspace.showPlace(1);
    workspace.togglePlay();
    rig.playStepByStep(2);
    workspace.undo();
    CHECK(shownId(rig) == first);
    CHECK(workspace.shownPlace() == 0);
    rig.playStepByStep(2);
    CHECK(workspace.isPlayheadShown());
    workspace.redo();
    CHECK(shownId(rig) == first);
    CHECK(workspace.shownPlace() == 1);
}

TEST_CASE("after undoing a change of the order while stopped, the same column is shown")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    rig.setOrder({second, first});
    workspace.showPlace(1);
    workspace.undo();
    CHECK(shownId(rig) == first);
    CHECK(workspace.shownPlace() == 0);
    workspace.redo();
    CHECK(shownId(rig) == first);
}

TEST_CASE("anyone can show the person a message")
{
    Rig rig;
    Ear ear(rig.app.workspace);
    rig.app.workspace.say("Select a group first.");
    CHECK(ear.message == "Select a group first.");
}

TEST_CASE("the pattern on screen holds still during a drag, and catches up afterwards")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    rig.put(0, 2, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(1);
    workspace.setDragging(true);
    rig.runSteps(2);
    CHECK(heardId(rig) == second);
    CHECK(shownId(rig) == first);
    workspace.setDragging(false);
    CHECK(shownId(rig) == second);
}

TEST_CASE("play says so when there is nothing to play")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    Ear ear(workspace);
    rig.put(0, 0, PatternBreak{});
    workspace.togglePlay();
    CHECK_FALSE(workspace.isPlaying());
    CHECK(ear.message == "Nothing to play. There is a pattern break on step 1.");
    ear.message.clear();
    workspace.setLooping(true);
    workspace.togglePlay();
    CHECK(ear.message.isNotEmpty());
}

TEST_CASE("playback that runs out of steps stops, and says so")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.togglePlay();
    rig.runSteps(1);
    Ear ear(workspace);
    rig.put(0, 0, PatternBreak{});
    rig.runSteps(2);
    CHECK_FALSE(workspace.isPlaying());
    CHECK(ear.modeChanges == 1);
    CHECK(ear.message == "Nothing to play. There is a pattern break on step 1.");
}

TEST_CASE("the end of the song is noticed although a key was pressed just then, and is told once")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.setWriting(false); // So that the key only sounds and the break stays.
    workspace.togglePlay();
    rig.runSteps(1);
    Ear ear(workspace);
    rig.put(0, 0, PatternBreak{});
    rig.process(2 * Rig::framesPerStep);
    REQUIRE(rig.app.engine.playhead().state == PlayState::nothingToPlay);
    const Press press = workspace.pressKey(Pitch(60));
    rig.run(0); // A screen refresh before the engine has got to the key.
    workspace.letGo(press);
    rig.run(100);
    CHECK_FALSE(workspace.isPlaying());
    CHECK(ear.message == "Nothing to play. There is a pattern break on step 1.");
    ear.message.clear();
    rig.run(100);
    CHECK(ear.message.isEmpty());

    // The button now means Play again, and not Stop.
    rig.put(0, 0, Empty{});
    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.isPlaying());
    CHECK(rig.app.engine.playhead().state == PlayState::playing);
}

TEST_CASE("a song that ends as soon as it starts does not look as if it plays")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, PatternBreak{});
    REQUIRE(rig.app.engine.play({0, 0})); // The engine has said once that there is nothing.
    rig.run(100);
    REQUIRE(rig.app.heard.heard().state == PlayState::nothingToPlay);

    rig.put(0, 0, Empty{});
    workspace.togglePlay();
    rig.put(0, 0, PatternBreak{}); // Before the engine gets to Play. It says the same again.
    rig.run(100);
    CHECK_FALSE(workspace.isPlaying());
}

TEST_CASE("a button that the engine has no room for does nothing, and says so")
{
    Rig rig;
    openTwoPatterns(rig);
    rig.put(0, 1, PatternBreak{});
    Workspace& workspace = rig.app.workspace;
    const Ear ear(workspace);
    rig.fillQueue();
    workspace.setLooping(true);
    CHECK_FALSE(workspace.isLooping());
    CHECK(ear.message.startsWith("The sound is not responding"));
    workspace.togglePlay();
    CHECK_FALSE(workspace.isPlaying());

    rig.run(100);
    workspace.setLooping(true);
    workspace.togglePlay();
    rig.playStepByStep(3);
    CHECK(workspace.isLooping());
    CHECK(rig.app.engine.playhead().position.place == 0);
}

TEST_CASE("when the engine refuses play, held notes sound on until they are let go")
{
    for (const int room : {0, 1, 2}) {
        INFO("Room for ", room);
        Rig rig;
        Workspace& workspace = rig.app.workspace;
        const Ear ear(workspace);
        rig.put(3, 1, noteWith(60));
        rig.put(5, 1, noteWith(67));

        const Press press = workspace.pressStep(1);
        rig.run(1000);
        rig.fillQueue(room);
        workspace.togglePlay();
        CHECK_FALSE(workspace.isPlaying());
        CHECK(ear.message.startsWith("The sound is not responding"));
        rig.run(1000);
        Rig::waitForTimers(); // Nothing may be sent later either.
        rig.runSteps(8);
        rig.app.engine.takeLevels();
        rig.run(1000);
        const Levels levels = rig.app.engine.takeLevels();
        CHECK(levels.tracks[3] > silent);
        CHECK(levels.tracks[5] > silent);

        workspace.letGo(press);
        rig.runSteps(1);
        CHECK(rig.run(1000) < silent);
    }
}

TEST_CASE("play ends the notes of a held slot and a held step, when the engine has just enough room")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(3, 9, noteWith(60));
    rig.put(5, 8, noteWith(67));
    workspace.tapSlot({0, 7});
    workspace.hearSlot({3, 9});
    workspace.pressStep(1);
    CHECK(rig.run(1000) > silent);
    rig.fillQueue(3);
    workspace.togglePlay();
    CHECK(workspace.isPlaying());
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("pressing play twice while the sound is held up leaves playback stopped")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.togglePlay();
    CHECK(workspace.isPlaying());
    workspace.togglePlay();
    CHECK_FALSE(workspace.isPlaying());
    rig.runSteps(2);
    CHECK(rig.app.engine.playhead().state == PlayState::stopped);
    CHECK_FALSE(workspace.isPlaying());
}

TEST_CASE("opening a song just after play leaves playback stopped, even when the sound is held up")
{
    Rig rig;
    rig.app.workspace.togglePlay();
    REQUIRE(rig.app.workspace.openSong(makeNewSong()).ok());
    rig.runSteps(2);
    CHECK(rig.app.engine.playhead().state == PlayState::stopped);
    CHECK_FALSE(rig.app.workspace.isPlaying());
}

TEST_CASE("a song is not opened while the engine refuses to stop, and starts stopped once it is")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    Song other = makeNewSong();
    other.name = "Other";
    other.patterns[0].at({0, 2}) = noteWith(72);
    workspace.togglePlay();
    rig.runSteps(1);

    rig.fillQueue();
    CHECK_FALSE(workspace.openSong(other).ok());
    CHECK(rig.app.editor.song().name != "Other");
    CHECK(rig.noteAt(0, 0));
    CHECK(workspace.isPlaying());
    rig.runSteps(1);
    CHECK(rig.app.engine.playhead().state == PlayState::playing);

    CHECK(workspace.openSong(other).ok());
    CHECK(rig.app.editor.song().name == "Other");
    CHECK_FALSE(workspace.isPlaying());
    rig.runSteps(1); // The old note fades out.
    CHECK(rig.run(4 * Rig::framesPerStep) < silent);
    CHECK(rig.app.engine.playhead().state == PlayState::stopped);
}

TEST_CASE("a damaged song does not end playback")
{
    Rig rig;
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    Song damaged = makeNewSong();
    damaged.order.clear();
    CHECK_FALSE(rig.app.workspace.openSong(damaged).ok());
    rig.runSteps(1);
    CHECK(rig.app.workspace.isPlaying());
    CHECK(rig.app.engine.playhead().state == PlayState::playing);
}

TEST_CASE("when the engine refuses stop, playback is still shown as playing")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.togglePlay();
    rig.runSteps(1);
    rig.fillQueue();
    workspace.togglePlay();
    CHECK(workspace.isPlaying());
    rig.runSteps(1);
    workspace.togglePlay();
    rig.run(100);
    CHECK_FALSE(workspace.isPlaying());
    CHECK(rig.app.engine.playhead().state == PlayState::stopped);
}

TEST_CASE("a tap halfway through a step lets the step end, then plays the tapped one")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    workspace.togglePlay();
    rig.runSteps(4);
    rig.run(Rig::framesPerStep / 2);
    REQUIRE(workspace.playhead().step == 4);
    workspace.tapSlot({0, 20});
    rig.run(Rig::framesPerStep / 2 - 100);
    CHECK(workspace.playhead().step == 4);
    rig.run(200);
    CHECK(workspace.playhead().step == 20);
}

TEST_CASE("a tap after the break moves only the cursor")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    rig.put(0, 8, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(2);
    rig.run(100);
    workspace.tapSlot({0, 12});
    CHECK(workspace.cursor() == SlotPosition{0, 12});
    rig.runSteps(1);
    CHECK(workspace.playhead().step == 3);
}

TEST_CASE("while stopped, a tap places the playhead only with the toggle on")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.tapSlot({0, 12});
    CHECK(workspace.playhead().step == 0);
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    rig.app.toggles.set(Toggle::playFromPatternStart, false);
    workspace.tapSlot({0, 12});
    CHECK(workspace.playhead().step == 12);
    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.playhead().step == 12);
}

TEST_CASE("a tapped glide note plays as a normal one, also while a key is held")
{
    const auto heard = [](bool glide) {
        Rig rig;
        rig.put(0, 6, Note{.pitch = Pitch{72}, .glide = glide});
        rig.app.workspace.setWriting(false);
        const Press key = rig.app.workspace.pressKey(Pitch{48});
        rig.run(1000);
        rig.app.workspace.hearSlot({0, 6});
        const std::vector<float> sound = render(rig, 3000);
        rig.app.workspace.letGo(key);
        rig.app.workspace.letGoOfNotes();
        return sound;
    };
    CHECK(haveSameSamples(heard(true), heard(false)));
}

TEST_CASE("a pressed note sounds until the finger lets go or begins to drag, and changes nothing")
{
    for (const bool drags : {false, true}) {
        Rig rig;
        Workspace& workspace = rig.app.workspace;
        rig.put(2, 6, noteWith(60, 90));
        workspace.select(SlotRect::spanning({0, 0}, {3, 8}));
        workspace.setDragging(true);
        workspace.hearSlot({2, 6});
        rig.runSteps(8); // Longer than a beat.
        CHECK(rig.run(1000) > silent);
        CHECK(workspace.selection() == SlotRect::spanning({0, 0}, {3, 8}));
        CHECK(workspace.velocity() == Velocity(127));
        if (drags)
            workspace.letGoOfNotes();
        else
            workspace.setDragging(false);
        rig.runSteps(1); // The fade-out.
        CHECK(rig.run(1000) < silent);
    }
}

TEST_CASE("a pressed note is silent with the toggle off, and the tap itself always is")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(2, 6, noteWith(60));
    workspace.tapSlot({2, 6});
    CHECK(rig.run(1000) < silent);
    rig.app.toggles.set(Toggle::hearTappedNote, false);
    workspace.hearSlot({2, 6});
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("a step sounds until the button is let go, and is silent with the toggle off")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(2, 1, noteWith(60));
    rig.put(5, 1, noteWith(67));
    const Press press = workspace.pressStep(1);
    CHECK(workspace.cursor() == SlotPosition{0, 1});
    rig.runSteps(8);
    CHECK(rig.run(1000) > silent);
    workspace.letGo(press);
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);

    rig.app.toggles.set(Toggle::hearStep, false);
    workspace.tapSlot({0, 0});
    workspace.pressStep(1);
    CHECK(rig.run(1000) < silent);
    workspace.stepBack();
    workspace.stepForward();
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("a step with an arrow key, which nobody lets go of, sounds for a beat")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(2, 1, noteWith(60));
    rig.put(5, 1, noteWith(67));
    workspace.stepForward();
    CHECK(rig.run(1000) > silent);
    rig.waitForTimers(600); // A beat lasts 500 ms.
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("while the song plays, a pressed slot is heard, but a step with its button or an arrow key is not")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(2, 30, noteWith(60));
    rig.put(2, 31, noteWith(60));
    workspace.togglePlay();
    rig.runSteps(1);
    workspace.select(SlotRect::single({2, 29}));
    workspace.letGo(workspace.pressStep(1));
    workspace.stepForward();
    CHECK(rig.run(1000) < silent);
    workspace.hearSlot({2, 30});
    CHECK(rig.run(1000) > silent);
}
