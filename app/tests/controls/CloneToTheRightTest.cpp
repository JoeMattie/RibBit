#include "Rig.h"

#include "core/edit/SongCommands.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// The first tracks of the grid, each with its first steps. What is not drawn is empty.
/// a to d are notes, x is a stop, E is an END mark, and a dot is an empty slot.
using Picture = std::vector<std::string>;

/// The notes differ in all that a copy has to keep.
Slot slotOf(char letter)
{
    if (letter == '.')
        return Empty{};
    if (letter == 'x')
        return Stop{};
    if (letter == 'E')
        return PatternBreak{};
    const int number = letter - 'a';
    return Note{.pitch = Pitch(60 + number),
                .instrument = InstrumentNumber(1 + number),
                .velocity = Velocity(70 + number),
                .glide = number % 2 == 1};
}

char letterOf(const Slot& slot)
{
    for (const char letter : {'.', 'x', 'E', 'a', 'b', 'c', 'd', 'e'})
        if (slot == slotOf(letter))
            return letter;
    return '?';
}

/// These are the last steps of a track.
std::string atTheEnd(const std::string& steps)
{
    return std::string(static_cast<std::size_t>(stepCount) - steps.size(), '.') + steps;
}

/// Every slot of the grid, one line for each track.
std::string wholeGrid(Picture tracks)
{
    tracks.resize(trackCount);
    std::string text;
    for (auto& track : tracks) {
        track.resize(stepCount, '.');
        text += track + "\n";
    }
    return text;
}

struct Playing {
    bool isPlaying, isLooping;
};
constexpr std::array allWaysToPlay{Playing{false, false}, Playing{true, false}, Playing{true, true}};

/// A song with two columns. Opening it leaves nothing to undo.
struct CloneRig : Rig {
    explicit CloneRig(const Picture& firstColumn, const Picture& secondColumn = {})
    {
        Song song = makeNewSong();
        for (const char* name : {"Instrument 2", "Instrument 3", "Instrument 4"})
            song.instruments.push_back({.name = name, .isDrum = false, .controls = {}});
        Column& second = song.order.emplace_back();
        for (int row = 0; row < rowCount; ++row) {
            second.at(row) = patternWithNumber(rowCount + row);
            song.patterns.push_back({.id = *second.at(row)});
        }
        fill(song, 0, firstColumn);
        fill(song, 1, secondColumn);
        REQUIRE(workspace.openSong(song).ok());
        deliverChanges();
    }

    void play(const Playing& how)
    {
        workspace.setLooping(how.isLooping);
        if (how.isPlaying)
            workspace.togglePlay();
        runSteps(1);
        REQUIRE(workspace.isPlaying() == how.isPlaying);
    }

    bool sounds() { return run(1000) > 0.0001f; }

    std::string shown() const
    {
        Picture tracks;
        for (const auto& steps : workspace.shownSlots().slots) {
            auto& track = tracks.emplace_back();
            for (const Slot& slot : steps)
                track += letterOf(slot);
        }
        return wholeGrid(tracks);
    }

    void check(const Picture& tracks, const SlotRect& selected) const
    {
        CHECK(shown() == wholeGrid(tracks));
        CHECK(workspace.selection() == selected);
        CHECK(workspace.cursor() == SlotPosition{selected.track, selected.step});
    }

    Workspace& workspace = app.workspace;

private:
    static void fill(Song& song, int place, const Picture& tracks)
    {
        for (int track = 0; track < static_cast<int>(tracks.size()); ++track) {
            const std::string& steps = tracks[static_cast<std::size_t>(track)];
            Pattern* pattern = song.findPattern(*song.order.at(static_cast<std::size_t>(place)).at(rowOf(track)));
            for (int step = 0; step < static_cast<int>(steps.size()); ++step)
                pattern->at(inPattern({track, step})) = slotOf(steps[static_cast<std::size_t>(step)]);
        }
    }
};

struct Clone {
    std::string what;
    Picture before;
    SlotRect selected; // The track, the step, how many tracks, how many steps. The first two count from 0.
    Picture after;
    SlotRect copy;
    bool gapsErase = true;
};

/// One press, Undo and Redo, while the song is stopped and while it plays. An END has to leave it enough steps to play.
void checkEach(const std::vector<Clone>& clones)
{
    for (const auto& clone : clones)
        for (const auto& how : allWaysToPlay) {
            CAPTURE(clone.what);
            CAPTURE(how.isPlaying);
            CAPTURE(how.isLooping);
            CloneRig rig(clone.before);
            rig.app.toggles.set(Toggle::pastedGapsErase, clone.gapsErase);
            rig.play(how);
            rig.workspace.select(clone.selected);

            CHECK(rig.workspace.canCloneToTheRight());
            rig.workspace.cloneToTheRight();
            rig.check(clone.after, clone.copy);
            rig.workspace.undo();
            rig.check(clone.before, clone.selected);
            CHECK_FALSE(rig.app.editor.canUndo());
            rig.workspace.redo();
            rig.check(clone.after, clone.copy);
        }
}

} // namespace

TEST_CASE("cloning to the right puts a note, a stop or a chord right behind itself, over what is there")
{
    checkEach({
        {"a note", {"a..."}, {0, 0, 1, 1}, {"aa.."}, {0, 1, 1, 1}},
        {"a note over another one", {"abc"}, {0, 0, 1, 1}, {"aac"}, {0, 1, 1, 1}},
        {"a note over the stop right behind it", {"ax.b"}, {0, 0, 1, 1}, {"aa.b"}, {0, 1, 1, 1}},
        {"a note among others", {"ccc", "dbd", "ccc"}, {1, 1, 1, 1}, {"ccc", "dbb", "ccc"}, {1, 2, 1, 1}},
        {"a stop", {"a.xb"}, {0, 2, 1, 1}, {"a.xx"}, {0, 3, 1, 1}},
        {"a chord", {"a.d", "bxd", "ccd", "d.d"}, {0, 0, 3, 1}, {"aad", "bbd", "ccd", "d.d"}, {0, 1, 3, 1}},
        {"a chord in two patterns", {"", "", "a", "b", "c"}, {2, 0, 3, 1}, {"", "", "aa", "bb", "cc"}, {2, 1, 3, 1}},
    });
}

TEST_CASE("a selection of several steps is cloned right behind itself, and Gaps erase decides about its empty slots")
{
    checkEach({
        {"gaps erase", {"a.b.dddd"}, {0, 0, 1, 4}, {"a.b.a.b."}, {0, 4, 1, 4}, true},
        {"gaps keep", {"a.b.dddd"}, {0, 0, 1, 4}, {"a.b.adbd"}, {0, 4, 1, 4}, false},
        {"gaps erase on two tracks", {"a.dd", ".bdd"}, {0, 0, 2, 2}, {"a.a.", ".b.b"}, {0, 2, 2, 2}, true},
        {"gaps keep on two tracks", {"a.dd", ".bdd"}, {0, 0, 2, 2}, {"a.ad", ".bdb"}, {0, 2, 2, 2}, false},
        {"a held note with its stop", {"a..xb.xd"}, {0, 0, 1, 4}, {"a..xa..x"}, {0, 4, 1, 4}, true},
        {"the same, and gaps keep", {"a..xb.xd"}, {0, 0, 1, 4}, {"a..xa.xx"}, {0, 4, 1, 4}, false},
        {"a held chord", {"a..xd", "b.x.d"}, {0, 0, 2, 4}, {"a..xa..x", "b.x.b.x."}, {0, 4, 2, 4}},
    });
}

TEST_CASE("cloning to the right treats an END mark as Paste does, and leaves one on another track alone")
{
    checkEach({
        {"right behind a note", {"..aE.b"}, {0, 2, 1, 1}, {"..aa.b"}, {0, 3, 1, 1}},
        {"behind a held note", {"a..xE..."}, {0, 0, 1, 4}, {"a..xa..x"}, {0, 4, 1, 4}},
        {"under a gap that erases", {"a..x.E.."}, {0, 0, 1, 4}, {"a..xa..x"}, {0, 4, 1, 4}, true},
        {"under a gap that does not", {"a..x.E.."}, {0, 0, 1, 4}, {"a..xaE.x"}, {0, 4, 1, 4}, false},
        {"on another track", {"..a.", "..b.", "...E"}, {0, 2, 2, 1}, {"..aa", "..bb", "...E"}, {0, 3, 2, 1}},
        {"in the selection", {"axE..."}, {0, 0, 1, 3}, {"axEaxE"}, {0, 3, 1, 3}},
    });
}

TEST_CASE("at the last step, cloning to the right leaves out what does not fit, and nothing begins again at step 1")
{
    checkEach({
        {"a note on step 31", {atTheEnd("a.")}, {0, 30, 1, 1}, {atTheEnd("aa")}, {0, 31, 1, 1}},
        {"one of four steps fits", {atTheEnd("a.bxd")}, {0, 27, 1, 4}, {atTheEnd("a.bxa")}, {0, 31, 1, 1}},
        {"two of four steps fit", {atTheEnd("a.bxdd")}, {0, 26, 1, 4}, {atTheEnd("a.bxa.")}, {0, 30, 1, 2}},
        {"one track has nothing that fits",
         {atTheEnd("abd"), atTheEnd(".cd")},
         {0, 29, 2, 2},
         {atTheEnd("aba"), atTheEnd(".c.")},
         {0, 31, 2, 1}},
    });
}

TEST_CASE("cloning to the right does nothing, and says so before, when no note or stop would land")
{
    struct Refusal {
        std::string what;
        Picture tracks;
        SlotRect selected;
    };
    const std::vector<Refusal> refusals{
        {"an empty slot", {".b", "cc"}, {0, 0, 1, 1}},
        {"empty slots", {"...bbb", "...ccc"}, {0, 0, 2, 3}},
        {"an END mark", {"...Eb"}, {0, 3, 1, 1}},
        {"END marks and gaps", {"...E.bbb"}, {0, 2, 1, 3}},
        {"a note on step 32", {"b" + std::string(30, '.') + "a"}, {0, 31, 1, 1}},
        {"a block that ends on step 32", {"b" + atTheEnd("a..x").substr(1)}, {0, 28, 1, 4}},
        {"a whole track", {"a.b"}, SlotRect::wholeTrack(0)},
        {"everything", {"a.b", "c"}, SlotRect::wholeGrid()},
        {"only a gap would fit, over a note", {atTheEnd(".abc")}, {0, 28, 1, 3}},
        {"only an END mark would fit", {atTheEnd("Eabc")}, {0, 28, 1, 3}},
    };
    for (const auto& refusal : refusals)
        for (const auto& how : allWaysToPlay) {
            CAPTURE(refusal.what);
            CAPTURE(how.isPlaying);
            CAPTURE(how.isLooping);
            CloneRig rig(refusal.tracks);
            rig.play(how);
            rig.workspace.select(refusal.selected);
            Ear ear(rig.workspace);

            CHECK_FALSE(rig.workspace.canCloneToTheRight());
            rig.workspace.cloneToTheRight();
            rig.check(refusal.tracks, refusal.selected);
            CHECK_FALSE(rig.app.editor.canUndo());
            CHECK(ear.selectionChanges == 0);
            CHECK(ear.message.isEmpty());
        }
}

TEST_CASE("cloning to the right waits while something is dragged")
{
    CloneRig rig({"a..."});
    rig.workspace.setDragging(true);
    CHECK_FALSE(rig.workspace.canCloneToTheRight());
    rig.workspace.cloneToTheRight();
    rig.check({"a..."}, {0, 0, 1, 1});

    rig.workspace.setDragging(false);
    CHECK(rig.workspace.canCloneToTheRight());
    rig.workspace.cloneToTheRight();
    rig.check({"aa.."}, {0, 1, 1, 1});
}

TEST_CASE("three presses go on to the right, and Undo and Redo take the same way, one copy at a time")
{
    struct Row {
        std::string what;
        SlotRect selected;
        std::array<Picture, 4> pictures; // At first, and after each press.
    };
    const std::vector<Row> rows{
        {"a note over all that a slot can hold", {0, 0, 1, 1}, {{{"abxEc"}, {"aaxEc"}, {"aaaEc"}, {"aaaac"}}}},
        {"a chord", {0, 0, 2, 1}, {{{"a...", "b.dd"}, {"aa..", "bbdd"}, {"aaa.", "bbbd"}, {"aaaa", "bbbb"}}}},
        {"a held note with its stop",
         {0, 0, 1, 3},
         {{{"a.xdddddd..."}, {"a.xa.xddd..."}, {"a.xa.xa.x..."}, {"a.xa.xa.xa.x"}}}},
    };
    for (const auto& row : rows)
        for (const auto& how : allWaysToPlay) {
            CAPTURE(row.what);
            CAPTURE(how.isPlaying);
            CAPTURE(how.isLooping);
            CloneRig rig(row.pictures[0]);
            rig.play(how);
            rig.workspace.select(row.selected);
            const auto checkAfter = [&](int presses) {
                CAPTURE(presses);
                SlotRect copy = row.selected;
                copy.step += presses * copy.steps;
                rig.check(row.pictures.at(static_cast<std::size_t>(presses)), copy);
            };
            for (int presses = 1; presses <= 3; ++presses) {
                rig.workspace.cloneToTheRight();
                checkAfter(presses);
            }
            for (int presses = 2; presses >= 0; --presses) {
                rig.workspace.undo();
                checkAfter(presses);
            }
            CHECK_FALSE(rig.app.editor.canUndo());
            for (int presses = 1; presses <= 3; ++presses) {
                rig.workspace.redo();
                checkAfter(presses);
            }
        }
}

TEST_CASE("a press onto the same notes changes nothing, moves the selection on, and Undo takes back an earlier edit")
{
    CloneRig rig({"aa.."});
    auto& workspace = rig.workspace;
    REQUIRE(workspace.change(setSlot(workspace.shownPlace(), {0, 4}, Stop{})));
    workspace.select({0, 0, 1, 1});
    const auto before = rig.app.editor.snapshot();
    workspace.cloneToTheRight();
    CHECK(rig.app.editor.snapshot() == before);
    rig.check({"aa..x"}, {0, 1, 1, 1});
    workspace.undo();
    rig.check({"aa.."}, {0, 1, 1, 1});
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a single note whose instrument is missing is cloned to the right with its number, silent, in one Undo")
{
    for (const auto& how : allWaysToPlay) {
        CAPTURE(how.isPlaying);
        CAPTURE(how.isLooping);
        CloneRig rig({"e..."});
        rig.play(how);
        Ear ear(rig.workspace);
        rig.workspace.select({0, 0, 1, 1});
        CHECK(rig.workspace.canCloneToTheRight());
        rig.workspace.cloneToTheRight();
        rig.check({"ee.."}, {0, 1, 1, 1});
        CHECK(ear.message.isEmpty());
        CHECK_FALSE(rig.sounds());
        CHECK(rig.app.editor.canUndo());
        rig.workspace.undo();
        rig.check({"e..."}, {0, 0, 1, 1});
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("presses go on up to the last step, and the next one is not possible")
{
    CloneRig rig({"b" + atTheEnd("a..").substr(1)});
    rig.workspace.select({0, 29, 1, 1});
    rig.workspace.cloneToTheRight();
    REQUIRE(rig.workspace.canCloneToTheRight());
    rig.workspace.cloneToTheRight();
    CHECK_FALSE(rig.workspace.canCloneToTheRight());
    rig.workspace.cloneToTheRight();
    rig.check({"b" + atTheEnd("aaa").substr(1)}, {0, 31, 1, 1});
}

TEST_CASE("cloning to the right ends the chord of the held keys first, with a key that has only just come")
{
    CloneRig rig({});
    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
    rig.workspace.setVelocity(Velocity(127));
    rig.workspace.select({0, 0, 3, 1});
    const auto chordOn = [&rig](int step) {
        std::vector<int> pitches;
        for (int track = 0; track < trackCount; ++track)
            if (const Note* note = rig.noteAt(track, step))
                pitches.push_back(note->pitch.value());
        return pitches;
    };
    const std::vector<int> wholeChord{60, 64, 67}, none;

    std::vector<Press> keys{rig.workspace.pressKey(Pitch(60)), rig.workspace.pressKey(Pitch(67))};
    rig.clock += std::chrono::milliseconds(200);
    keys.push_back(rig.workspace.pressKey(Pitch(64)));
    REQUIRE(rig.workspace.hasWaitingKeys());
    CHECK(rig.workspace.canCloneToTheRight());
    rig.workspace.cloneToTheRight();
    CHECK(chordOn(0) == wholeChord);
    CHECK(chordOn(1) == wholeChord);
    for (const Press key : keys)
        rig.workspace.letGo(key); // Auto step stays out of it, because the chord is over.
    CHECK(chordOn(2) == none);
    CHECK(rig.workspace.selection() == SlotRect{0, 1, 3, 1});

    rig.workspace.undo();
    CHECK(chordOn(0) == wholeChord);
    CHECK(chordOn(1) == none);
    CHECK(rig.workspace.selection() == SlotRect{0, 0, 3, 1});
    rig.workspace.undo();
    CHECK(chordOn(0) == none);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("with Write off, held keys change nothing about cloning to the right")
{
    CloneRig rig({"a..x"});
    rig.workspace.setWriting(false);
    rig.workspace.select({0, 0, 1, 4});
    const Press key = rig.workspace.pressKey(Pitch(72));
    rig.workspace.cloneToTheRight();
    CHECK(rig.sounds()); // Still the key, because a copy of several slots makes no sound.
    rig.workspace.letGo(key);
    rig.runSteps(1);
    CHECK_FALSE(rig.sounds());
    rig.check({"a..xa..x"}, {0, 4, 1, 4});
    rig.workspace.undo();
    rig.check({"a..x"}, {0, 0, 1, 4});
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the clone of a single note sounds for a beat, also while the song plays, and any other is silent")
{
    struct Sound {
        std::string what;
        Picture tracks;
        SlotRect selected;
        bool isHeard;
    };
    const std::vector<Sound> clones{
        {"a note", {atTheEnd("a...")}, {0, 28, 1, 1}, true},
        {"a stop", {atTheEnd("x...")}, {0, 28, 1, 1}, false},
        {"a chord", {atTheEnd("a..."), atTheEnd("c...")}, {0, 28, 2, 1}, false},
    };
    for (const auto& clone : clones)
        for (const auto& how : allWaysToPlay) {
            CAPTURE(clone.what);
            CAPTURE(how.isPlaying);
            CAPTURE(how.isLooping);
            CloneRig rig(clone.tracks);
            REQUIRE(rig.app.editor.apply(setTempo(Tempo(200))).ok()); // A beat is 300 ms.
            rig.play(how);
            rig.workspace.select(clone.selected);
            REQUIRE_FALSE(rig.sounds());
            rig.workspace.cloneToTheRight();
            CHECK(rig.sounds() == clone.isHeard);
            if (!clone.isHeard)
                continue;
            rig.waitForTimers(400);
            rig.runSteps(1);
            CHECK_FALSE(rig.sounds());
        }
}

TEST_CASE("a song that plays also plays what was just cloned to the right")
{
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        CloneRig rig({"....ax"});
        rig.play({true, isLooping});
        rig.workspace.select({0, 4, 1, 2});
        rig.workspace.cloneToTheRight();
        const auto soundsOn = [&rig](int step) { // Counted from 1.
            constexpr int blockLimit = 1000;
            int blocks = 0;
            while (rig.workspace.playhead().step != step - 1 && blocks < blockLimit) {
                rig.run(1000);
                ++blocks;
            }
            REQUIRE_MESSAGE(rig.workspace.playhead().step == step - 1,
                            "expected step ", step - 1, ", saw ", rig.workspace.playhead().step);
            rig.run(2000); // A note that was let go has faded by now.
            return rig.sounds();
        };
        CHECK_FALSE(soundsOn(4));
        CHECK(soundsOn(5));
        CHECK_FALSE(soundsOn(6));
        CHECK(soundsOn(7));
        CHECK_FALSE(soundsOn(8));
    }
}

TEST_CASE("when the song has gone on to another column, cloning to the right copies what is selected there")
{
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        const Picture first{"a..."}, second{"c..."};
        CloneRig rig(first, second);
        rig.play({true, isLooping});
        rig.workspace.select({0, 0, 1, 1});
        rig.playStepByStep(stepCount);
        const int onScreen = isLooping ? 0 : 1; // Loop keeps the column.
        REQUIRE(rig.workspace.shownPlace() == onScreen);
        rig.workspace.cloneToTheRight();
        rig.check({isLooping ? "aa.." : "cc.."}, {0, 1, 1, 1});
        rig.workspace.showPlace(1 - onScreen);
        CHECK(rig.shown() == wholeGrid(isLooping ? second : first));
    }
}

TEST_CASE("cloning to the right leaves alone what the Copy command holds")
{
    CloneRig rig({"a...b"});
    rig.workspace.select({0, 4, 1, 1});
    rig.workspace.copy();
    rig.workspace.select({0, 0, 1, 1});
    rig.workspace.cloneToTheRight();
    rig.workspace.select({0, 2, 1, 1});
    rig.workspace.paste();
    CHECK(rig.shown() == wholeGrid({"aab.b"}));
}
