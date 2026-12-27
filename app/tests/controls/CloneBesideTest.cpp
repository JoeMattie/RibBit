// While Clone waits, an arrow key places its copy right beside the original.

#include "CloneRig.h"

#include "core/edit/SongCommands.h"

#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotDistance up{.tracks = -1}, down{.tracks = 1}, left{.steps = -1}, right{.steps = 1};

/// These are the last tracks of the grid.
Picture atTheBottom(const Picture& tracks)
{
    Picture all(static_cast<std::size_t>(trackCount) - tracks.size());
    all.insert(all.end(), tracks.begin(), tracks.end());
    return all;
}

struct Placing {
    std::string what;
    Picture before;
    SlotRect selected; // The track, the step, how many tracks, how many steps. The first two count from 0.
    SlotDistance direction;
    Picture after;
    SlotRect copy;
    bool gapsErase = true;
};

void startCloning(CloneRig& rig, const SlotRect& selected)
{
    rig.workspace.select(selected);
    rig.workspace.pressClone();
    REQUIRE(rig.workspace.isCloning());
}

/// One copy, Undo and Redo, while the song is stopped and while it plays.
void checkEach(const std::vector<Placing>& placings)
{
    for (const auto& placing : placings)
        for (const auto& how : allWaysToPlay) {
            CAPTURE(placing.what);
            CAPTURE(how.isPlaying);
            CAPTURE(how.isLooping);
            CloneRig rig(placing.before);
            rig.app.toggles.set(Toggle::pastedGapsErase, placing.gapsErase);
            rig.play(how);
            startCloning(rig, placing.selected);

            rig.workspace.placeCloneBeside(placing.direction);
            rig.check(placing.after, placing.copy);
            CHECK_FALSE(rig.workspace.isDragging());
            rig.workspace.undo();
            rig.check(placing.before, placing.selected);
            CHECK_FALSE(rig.app.editor.canUndo());
            rig.workspace.redo();
            rig.check(placing.after, placing.copy);
        }
}

} // namespace

TEST_CASE("the copy lands right beside the original, as far away as the selection is high or wide")
{
    const Picture note{"ccc", "cac", "ccc"}, block{"", "", "...a.b", "....x."};
    checkEach({
        {"a note up", note, {1, 1, 1, 1}, up, {"cac", "cac", "ccc"}, {0, 1, 1, 1}},
        {"a note down", note, {1, 1, 1, 1}, down, {"ccc", "cac", "cac"}, {2, 1, 1, 1}},
        {"a note to the left", note, {1, 1, 1, 1}, left, {"ccc", "aac", "ccc"}, {1, 0, 1, 1}},
        {"a note to the right", note, {1, 1, 1, 1}, right, {"ccc", "caa", "ccc"}, {1, 2, 1, 1}},
        {"a block up", block, {2, 3, 2, 3}, up, {"...a.b", "....x.", "...a.b", "....x."}, {0, 3, 2, 3}},
        {"a block down", block, {2, 3, 2, 3}, down, {"", "", "...a.b", "....x.", "...a.b", "....x."}, {4, 3, 2, 3}},
        {"a block to the left", block, {2, 3, 2, 3}, left, {"", "", "a.ba.b", ".x..x."}, {2, 0, 2, 3}},
        {"a block to the right", block, {2, 3, 2, 3}, right, {"", "", "...a.ba.b", "....x..x."}, {2, 6, 2, 3}},
    });
}

TEST_CASE("the copy replaces what is in its way, also an END mark, and Gaps erase decides about its empty slots")
{
    checkEach({
        {"a stop above", {"x..b", "a..."}, {1, 0, 1, 1}, up, {"a..b", "a..."}, {0, 0, 1, 1}},
        {"an END mark to the left", {"..Ea"}, {0, 3, 1, 1}, left, {"..aa"}, {0, 2, 1, 1}},
        {"gaps erase above", {"dddd", "a.b."}, {1, 0, 1, 4}, up, {"a.b.", "a.b."}, {0, 0, 1, 4}, true},
        {"gaps keep above", {"dddd", "a.b."}, {1, 0, 1, 4}, up, {"adbd", "a.b."}, {0, 0, 1, 4}, false},
        {"gaps erase to the left", {"dddda.b."}, {0, 4, 1, 4}, left, {"a.b.a.b."}, {0, 0, 1, 4}, true},
        {"gaps keep to the left", {"dddda.b."}, {0, 4, 1, 4}, left, {"adbda.b."}, {0, 0, 1, 4}, false},
    });
}

TEST_CASE("what does not fit at an edge is left out, and the copy that is selected ends there")
{
    checkEach({
        {"above track 1", {"d", "a", "b", "c"}, {1, 0, 3, 1}, up, {"c", "a", "b", "c"}, {0, 0, 1, 1}},
        {"below track 16",
         atTheBottom({"a", "b", "c", "d"}),
         {trackCount - 4, 0, 3, 1},
         down,
         atTheBottom({"a", "b", "c", "a"}),
         {trackCount - 1, 0, 1, 1}},
        {"before step 1", {"dda.bx"}, {0, 2, 1, 4}, left, {"bxa.bx"}, {0, 0, 1, 2}},
        {"behind step 32", {atTheEnd("a.bxdd")}, {0, 26, 1, 4}, right, {atTheEnd("a.bxa.")}, {0, 30, 1, 2}},
    });
}

TEST_CASE("Clone waits on and nothing happens when no note or stop would land, and another direction still works")
{
    struct Refusal {
        std::string what;
        Picture tracks;
        SlotRect selected;
        SlotDistance refused, possible;
    };
    const std::vector<Refusal> refusals{
        {"above track 1", {"a", "c"}, {0, 0, 1, 1}, up, down},
        {"below track 16", atTheBottom({"c", "a"}), {trackCount - 1, 0, 1, 1}, down, up},
        {"before step 1", {"ac"}, {0, 0, 1, 1}, left, right},
        {"behind step 32", {atTheEnd("ca")}, {0, stepCount - 1, 1, 1}, right, left},
        {"only a gap would fit, over a note", {"d", "a", ""}, {1, 0, 2, 1}, up, right},
        {"only an END mark would fit, over a note", {"da..E"}, {0, 1, 1, 4}, left, right},
        {"a whole track to the left", {"", "a.b"}, SlotRect::wholeTrack(1), left, up},
    };
    for (const auto& refusal : refusals)
        for (const auto& how : allWaysToPlay) {
            CAPTURE(refusal.what);
            CAPTURE(how.isPlaying);
            CAPTURE(how.isLooping);
            CloneRig rig(refusal.tracks);
            rig.play(how);
            startCloning(rig, refusal.selected);
            {
                Ear ear(rig.workspace);
                rig.workspace.placeCloneBeside(refusal.refused);
                CHECK(ear.selectionChanges == 0);
                CHECK(ear.modeChanges == 0);
                CHECK(ear.message.isEmpty());
            }
            rig.check(refusal.tracks, refusal.selected);
            CHECK(rig.workspace.isCloning());
            CHECK_FALSE(rig.app.editor.canUndo());

            rig.workspace.placeCloneBeside(refusal.possible);
            CHECK_FALSE(rig.workspace.isHalfDone());
            CHECK(rig.app.editor.canUndo());
        }
}

TEST_CASE("nothing is placed without Clone, while Select waits, or while a finger holds the copy on the grid")
{
    CloneRig rig({"", "a"});
    rig.workspace.select({1, 0, 1, 1});
    rig.workspace.placeCloneBeside(up);
    rig.check({"", "a"}, {1, 0, 1, 1});

    rig.workspace.pressSelect();
    rig.workspace.placeCloneBeside(up);
    CHECK(rig.workspace.isSelecting());
    rig.workspace.cancelHalfDone();
    rig.check({"", "a"}, {1, 0, 1, 1});

    startCloning(rig, {1, 0, 1, 1});
    rig.workspace.setDragging(true);
    rig.workspace.placeCloneBeside(up);
    CHECK(rig.workspace.isCloning());
    rig.workspace.setDragging(false);
    rig.check({"", "a"}, {1, 0, 1, 1});
    rig.workspace.placeCloneBeside(up);
    rig.check({"a", "a"}, {0, 0, 1, 1});
}

TEST_CASE("a copy over the same notes changes nothing but ends Clone and selects them")
{
    CloneRig rig({"a", "a"});
    startCloning(rig, {1, 0, 1, 1});
    const auto before = rig.app.editor.snapshot();
    rig.workspace.placeCloneBeside(up);
    CHECK(rig.app.editor.snapshot() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK_FALSE(rig.workspace.isHalfDone());
    rig.check({"a", "a"}, {0, 0, 1, 1});
}

TEST_CASE("a row without a pattern gets one for the copy, and Undo takes both away")
{
    CloneRig rig({"", "", "", "", "a"});
    Song song = rig.app.editor.song();
    song.order.front().at(0).reset();
    REQUIRE(rig.workspace.openSong(song).ok());
    rig.deliverChanges();
    startCloning(rig, {4, 0, 1, 1});
    rig.workspace.placeCloneBeside(up);
    rig.check({"", "", "", "a", "a"}, {3, 0, 1, 1});
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(rig.app.editor.song().order.front().at(0).has_value());
    rig.workspace.undo();
    rig.check({"", "", "", "", "a"}, {4, 0, 1, 1});
    CHECK(rig.app.editor.song() == song);
}

TEST_CASE("the copy of a single note sounds for a beat, also while the song plays, and any other is silent")
{
    struct Sound {
        std::string what;
        Picture tracks;
        SlotRect selected;
        bool isHeard;
    };
    const std::vector<Sound> sounds{
        {"a note", {"", "", atTheEnd("a...")}, {2, 28, 1, 1}, true},
        {"a stop", {"", "", atTheEnd("x...")}, {2, 28, 1, 1}, false},
        {"a chord", {"", "", atTheEnd("a..."), atTheEnd("c...")}, {2, 28, 2, 1}, false},
    };
    for (const auto& sound : sounds)
        for (const auto& how : allWaysToPlay) {
            CAPTURE(sound.what);
            CAPTURE(how.isPlaying);
            CAPTURE(how.isLooping);
            CloneRig rig(sound.tracks);
            REQUIRE(rig.app.editor.apply(setTempo(Tempo(200))).ok()); // A beat is 300 ms.
            rig.play(how);
            startCloning(rig, sound.selected);
            REQUIRE_FALSE(rig.sounds());
            rig.workspace.placeCloneBeside(up);
            CHECK(rig.sounds() == sound.isHeard);
            if (!sound.isHeard)
                continue;
            rig.waitForTimers(400);
            rig.runSteps(1);
            CHECK_FALSE(rig.sounds());
        }
}

TEST_CASE("a key that is held while Clone waits is only heard, also when the copy lands")
{
    CloneRig rig({"", "a"});
    startCloning(rig, {1, 0, 1, 1});
    const Press key = rig.workspace.pressKey(Pitch(72));
    rig.workspace.placeCloneBeside(up);
    CHECK(rig.sounds());
    rig.workspace.letGo(key);
    rig.runSteps(1);
    rig.check({"a", "a"}, {0, 0, 1, 1});
    rig.workspace.undo();
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the copy goes into the column on screen although the song has moved on, and then the screen catches up")
{
    const Picture second{"c..."};
    CloneRig rig({"", "a..."}, second);
    rig.play({true, false});
    startCloning(rig, {1, 0, 1, 1});
    rig.playStepByStep(stepCount);
    REQUIRE(rig.workspace.shownPlace() == 0);
    rig.workspace.placeCloneBeside(up);
    CHECK(rig.workspace.shownPlace() == 1);
    CHECK(rig.shown() == wholeGrid(second));
    rig.workspace.showPlace(0);
    CHECK(rig.shown() == wholeGrid({"a...", "a..."}));
}

TEST_CASE("placing the copy with an arrow leaves alone what the Copy command holds")
{
    CloneRig rig({"b", "a"});
    rig.workspace.select({0, 0, 1, 1});
    rig.workspace.copy();
    startCloning(rig, {1, 0, 1, 1});
    rig.workspace.placeCloneBeside(right);
    rig.workspace.select({3, 0, 1, 1});
    rig.workspace.paste();
    CHECK(rig.shown() == wholeGrid({"b", "aa", "", "b"}));
}
