#include "Rig.h"

#include <algorithm>
#include <cmath>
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

TEST_CASE("back to start goes to the first pattern, also while playing")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    workspace.showPattern(second, 1);
    workspace.togglePlay();
    rig.runSteps(3);
    CHECK(workspace.playhead().pattern == second);
    workspace.backToStart();
    rig.run(100);
    CHECK(workspace.isPlaying());
    CHECK(workspace.shownPatternId() == first);
    CHECK(workspace.playhead() == PlayPosition{first, 0, 0});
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

TEST_CASE("the screen follows the song into the next pattern, and loop stays in one")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    rig.put(0, 4, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(4);
    rig.run(100);
    CHECK(workspace.shownPatternId() == second);

    workspace.togglePlay();
    workspace.showPattern(first, 0);
    workspace.setLooping(true);
    workspace.togglePlay();
    rig.runSteps(9);
    CHECK(workspace.shownPatternId() == first);
    CHECK(workspace.isPlayheadShown());
}

TEST_CASE("another pattern can be looked at while the song plays")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    workspace.togglePlay();
    rig.runSteps(1);
    workspace.showPattern(second, 1);
    rig.runSteps(2);
    CHECK(workspace.shownPatternId() == second);
    CHECK_FALSE(workspace.isPlayheadShown());
}

TEST_CASE("the pattern on screen holds still during a drag, and catches up afterwards")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    rig.put(0, 2, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(1);
    workspace.setDragging(true);
    rig.runSteps(2);
    CHECK(workspace.playhead().pattern == second);
    CHECK(workspace.shownPatternId() == first);
    workspace.setDragging(false);
    CHECK(workspace.shownPatternId() == second);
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
    REQUIRE(rig.app.engine.play({PatternId{1}, 0, 0})); // The engine has said once that there is nothing.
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
    rig.openTwoPatterns();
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
    CHECK(rig.app.engine.playhead().position.pattern == PatternId{1});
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

TEST_CASE("pressed notes are silent while the song plays")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(2, 30, noteWith(60));
    workspace.togglePlay();
    rig.runSteps(1);
    workspace.hearSlot({2, 30});
    CHECK(rig.run(1000) < silent);
}
