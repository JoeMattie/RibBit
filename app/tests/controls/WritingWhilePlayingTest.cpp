#include "WritingRig.h"

#include <algorithm>
#include <functional>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Lets this much sound go by, with a screen refresh as often as in the app, and adds it to the rest.
void listen(WritingRig& rig, int frames, std::vector<float>& heard)
{
    constexpr int framesPerRefresh = 750;
    REQUIRE(frames % framesPerRefresh == 0);
    std::vector<float> left(framesPerRefresh);
    std::vector<float> right(framesPerRefresh);
    for (int done = 0; done < frames; done += framesPerRefresh) {
        rig.app.engine.process(left.data(), right.data(), framesPerRefresh);
        rig.model.refreshHeardPlayhead();
        heard.insert(heard.end(), left.begin(), left.end());
    }
}

void playSteps(WritingRig& rig, int steps)
{
    std::vector<float> heard;
    listen(rig, steps * Rig::framesPerStep, heard);
}

/// The notes in the first row of this place on one step. Steps count from 1.
juce::String slotsAt(WritingRig& rig, int place, int step)
{
    juce::StringArray slots;
    const Song& song = rig.app.editor.song();
    const auto grid = slotsOf(song, song.order.at(static_cast<std::size_t>(place)));
    for (int track = 0; track < tracksInPattern; ++track) {
        const auto* note = std::get_if<Note>(&grid.at({track, step - 1}));
        slots.add(note ? piano::nameOf(note->pitch) : juce::String("-"));
    }
    return slots.joinIntoString(" ");
}

} // namespace

TEST_CASE("a chord sounds the same with Write on and off until the song next comes to its step")
{
    constexpr int half = Rig::framesPerStep / 2;
    // The step that the chord goes to: one that is over, the one that sounds, and one that comes when the keys are up.
    for (const int step : {2, 4, 20}) {
        CAPTURE(step);
        std::vector<std::vector<float>> versions;
        for (const bool isWriting : {true, false}) {
            WritingRig rig;
            for (int track = 0; track < 4; ++track) {
                rig.put(track, 1, noteWith(72 + track));
                rig.put(track, 3, Note{.pitch = Pitch(74 - track), .glide = track % 2 == 1});
                rig.put(track, 14, Stop{});
            }
            rig.cursorOn(1, step);
            rig.app.workspace.setWriting(isWriting);
            rig.app.workspace.togglePlay();
            auto& heard = versions.emplace_back();
            listen(rig, 3 * Rig::framesPerStep + half, heard); // Now step 4 has begun.
            rig.touch(1, 55);
            listen(rig, 750, heard);
            rig.touch(2, 52);
            listen(rig, 750, heard);
            rig.touch(3, 48); // Every new key moves the others to other tracks in the grid.
            listen(rig, half, heard);
            rig.lift(2);
            listen(rig, half, heard);
            rig.lift(1);
            rig.lift(3);
            listen(rig, 12 * Rig::framesPerStep, heard); // Not yet step 20.
            CHECK(rig.slotsOn(step).startsWith("C-1 E-1 G-1") == isWriting);
        }
        CHECK(versions.at(0) == versions.at(1));
        CHECK(*std::ranges::max_element(versions.at(0)) > silent);
    }
}

TEST_CASE("the song plays a chord that was written while it played from the next time round, until the next stops")
{
    WritingRig rig;
    rig.app.toggles.set(Toggle::moveCursorAfterNote, false);
    for (int track = 0; track < 3; ++track)
        rig.put(track, 9, Stop{});
    rig.cursorOn(1, 5);
    rig.app.workspace.togglePlay();
    playSteps(rig, 7);
    rig.holdFingers(3);
    rig.letGoOfFingers(3);
    playSteps(rig, stepCount - 5);
    CHECK(rig.tracksHeard() == ""); // Listening takes a step and a bit, so this is step 4.
    playSteps(rig, 1);
    CHECK(rig.tracksHeard() == "1 2 3");
    playSteps(rig, 4);
    CHECK(rig.tracksHeard() == "");
}

TEST_CASE("when the song comes to the step while the keys are held, its notes ring on after they go up")
{
    WritingRig rig;
    rig.cursorOn(1, 5);
    rig.app.workspace.togglePlay();
    playSteps(rig, 3);
    for (const int finger : {3, 1, 2})
        rig.touch(finger, chord.at(static_cast<std::size_t>(finger - 1)));
    playSteps(rig, 2);
    CHECK(rig.tracksHeard() == "1 2 3");
    rig.letGoOfFingers(3);
    CHECK(rig.tracksHeard() == "1 2 3");
    CHECK(rig.slotsOn(5) == "C-1 E-1 G-1 -");
}

TEST_CASE("a chord stays in the pattern and on the step of its first key when the music shows another pattern")
{
    WritingRig rig;
    rig.openTwoColumns();
    auto& workspace = rig.app.workspace;
    rig.cursorOn(1, 32);
    workspace.togglePlay();
    playSteps(rig, 31);
    rig.touch(1, 52);
    playSteps(rig, 2);
    REQUIRE(workspace.shownPlace() == 1);
    rig.touch(2, 48);
    rig.touch(3, 55);
    CHECK(slotsAt(rig, 0, 32) == "C-1 E-1 G-1 -");
    CHECK(slotsAt(rig, 1, 32) == "- - - -");
    CHECK(rig.cursor() == "1:32");
    CHECK(workspace.shownPlace() == 1);
    rig.letGoOfFingers(3);
    CHECK(rig.cursor() == "1:1");

    rig.touch(1, 60);
    rig.lift(1);
    CHECK(slotsAt(rig, 1, 1) == "C-2 - - -");
    workspace.undo();
    CHECK(workspace.shownPlace() == 1);
    CHECK(slotsAt(rig, 0, 32) == "C-1 E-1 G-1 -");
    workspace.undo(); // As with any note in another pattern, the screen shows what changed.
    CHECK(slotsAt(rig, 0, 32) == "- - - -");
    CHECK(workspace.shownPlace() == 0);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a key that cannot be written begins no chord, so the next one writes in the pattern on screen by then")
{
    WritingRig rig;
    rig.openTwoColumns();
    auto& workspace = rig.app.workspace;
    rig.cursorOn(1, 32);
    workspace.setInstrument(InstrumentNumber(9)); // There is none with this number.
    workspace.togglePlay();
    playSteps(rig, 31);
    REQUIRE(workspace.shownPlace() == 0);
    rig.touch(1, 52);
    playSteps(rig, 2);
    REQUIRE(workspace.shownPlace() == 1);
    workspace.setInstrument(InstrumentNumber(1));
    rig.touch(2, 48);
    CHECK(slotsAt(rig, 0, 32) == "- - - -");
    CHECK(slotsAt(rig, 1, 32) == "C-1 - - -");
    rig.letGoOfFingers(2);
    CHECK(rig.cursor() == "1:1");
    CHECK(rig.undoAll() == 1);
}

TEST_CASE("a waiting key refused at the pattern limit releases its sound when its finger goes up")
{
    WritingRig rig;
    Song song = songWithFourPatterns();
    song.patterns.clear();
    for (int number = 0; number < mostPatterns; ++number) {
        Pattern pattern;
        pattern.id = patternWithNumber(number);
        if (number >= rowCount)
            pattern.at({0, 0}) = Note{};
        song.patterns.push_back(pattern);
    }
    song.order.push_back(Column::with(patternWithNumber(0))); // Its fourth row is empty.
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.deliverChanges();
    Ear ear(rig.app.workspace);
    rig.cursorOn(14, 1);
    rig.app.workspace.togglePlay();
    playSteps(rig, 1);
    rig.touch(1, 48);
    playSteps(rig, 32);
    REQUIRE(rig.app.workspace.shownPlace() == 1);
    rig.clock += std::chrono::milliseconds{500};
    rig.touch(2, 52);
    rig.lift(1);
    CHECK(ear.message.contains("patterns at most"));
    CHECK(rig.keysDown() == "");
    rig.lift(2);
    std::vector<float> heard;
    listen(rig, 80 * 750, heard); // Let the release fade.
    heard.clear();
    listen(rig, 750, heard);
    CHECK(*std::ranges::max_element(heard) <= silent);
    rig.app.workspace.togglePlay();
}

TEST_CASE("a refused waiting key releases its shared pitch without stopping the key that stays down")
{
    WritingRig rig;
    Song song = songWithFourPatterns();
    song.patterns.clear();
    for (int number = 0; number < mostPatterns; ++number) {
        Pattern pattern;
        pattern.id = patternWithNumber(number);
        if (number >= rowCount)
            pattern.at({0, 0}) = Note{};
        song.patterns.push_back(pattern);
    }
    song.order.push_back(Column::with(patternWithNumber(0))); // Its fourth row is empty.
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.deliverChanges();
    Ear ear(rig.app.workspace);
    rig.cursorOn(14, 1);
    rig.app.workspace.togglePlay();
    playSteps(rig, 1);
    rig.touch(1, 48);
    rig.touch(2, 48);
    playSteps(rig, 32);
    REQUIRE(rig.app.workspace.shownPlace() == 1);
    rig.clock += std::chrono::milliseconds{500};
    rig.touch(3, 48);
    rig.lift(1);
    CHECK(ear.message.contains("patterns at most"));
    CHECK(rig.keysDown() == "C-1");
    rig.lift(3);
    std::vector<float> heard;
    listen(rig, 80 * 750, heard);
    heard.clear();
    listen(rig, 750, heard);
    CHECK(*std::ranges::max_element(heard) > silent);
    rig.lift(2);
    heard.clear();
    listen(rig, 80 * 750, heard);
    heard.clear();
    listen(rig, 750, heard);
    CHECK(*std::ranges::max_element(heard) <= silent);
    rig.app.workspace.togglePlay();
}

TEST_CASE("another pattern that somebody chooses ends the chord, and the next key writes there")
{
    const std::vector<std::function<void(Workspace&)>> choices{
        [](Workspace& w) { w.goToPlace(1); },
        [](Workspace& w) { w.goToSlot({1, 0}); },
        [](Workspace& w) { w.selectInOrder(1, std::nullopt); },
    };
    for (std::size_t choice = 0; choice < choices.size(); ++choice)
        for (const bool isPlaying : {true, false}) {
            CAPTURE(choice);
            CAPTURE(isPlaying);
            WritingRig rig;
            rig.openTwoColumns();
            if (isPlaying)
                rig.app.workspace.togglePlay();
            rig.holdFingers(2);
            choices.at(choice)(rig.app.workspace);
            rig.touch(3, 55);
            CHECK(slotsAt(rig, 0, 1) == "C-1 E-1 - -");
            CHECK(slotsAt(rig, 1, 1) == "G-1 - - -");
            rig.letGoOfFingers(3);
            CHECK(rig.cursor() == "1:2");
            CHECK(rig.undoAll() == 2);
        }
}

TEST_CASE("To start ends a chord whose pattern the music has left")
{
    WritingRig rig;
    rig.openTwoColumns();
    rig.app.workspace.goToPlace(1);
    rig.app.workspace.togglePlay();
    playSteps(rig, 1);
    rig.holdFingers(2);
    rig.app.workspace.backToStart();
    rig.touch(3, 55);
    CHECK(slotsAt(rig, 1, 1) == "C-1 E-1 - -");
    CHECK(slotsAt(rig, 0, 1) == "G-1 - - -");
}

TEST_CASE("one Undo and one Redo of a chord while the song plays leave the screen where it is")
{
    for (const bool watchesMusic : {true, false}) // Or somebody looks at the other pattern meanwhile.
        for (const bool isLooping : {false, true})
            for (const int track : {1, 6}) // The second row has no pattern yet, so the chord brings one.
                for (const bool keysAreUp : {true, false}) {
                    CAPTURE(watchesMusic);
                    CAPTURE(isLooping);
                    CAPTURE(track);
                    CAPTURE(keysAreUp);
                    WritingRig rig;
                    auto& workspace = rig.app.workspace;
                    rig.openTwoColumns();
                    Song before = rig.app.editor.song();
                    before.order.at(0).at(1).reset();
                    REQUIRE(workspace.openSong(before).ok());
                    rig.deliverChanges();
                    workspace.togglePlay();
                    playSteps(rig, 2);
                    if (!watchesMusic)
                        workspace.showPlace(1);
                    workspace.setLooping(isLooping);
                    const int shown = workspace.shownPlace();
                    REQUIRE(shown == (watchesMusic ? 0 : 1));
                    rig.cursorOn(track, 10);
                    Ear ear(workspace);
                    rig.holdFingers(3);
                    if (keysAreUp)
                        rig.letGoOfFingers(3);
                    playSteps(rig, 1);
                    const Song written = rig.app.editor.song();
                    CHECK(rig.notesWritten() == 3);

                    workspace.undo();
                    rig.deliverChanges();
                    CHECK(rig.app.editor.song() == before);
                    playSteps(rig, 1);
                    workspace.redo();
                    rig.deliverChanges();
                    CHECK(rig.app.editor.song() == written);
                    playSteps(rig, 1);
                    workspace.undo();
                    rig.deliverChanges();
                    CHECK(workspace.shownPlace() == shown);
                    CHECK(ear.patternChanges == 0);
                    CHECK_FALSE(rig.app.editor.canUndo());
                    CHECK(workspace.isPlaying());

                    // The music still brings its next pattern to the screen, unless the one there loops.
                    playSteps(rig, stepCount);
                    CHECK(workspace.shownPlace() == (isLooping ? shown : 1));
                }
}

TEST_CASE("while the song plays, the same pitch held by two keys sounds on until the last of them is up")
{
    for (const bool secondGoesFirst : {true, false}) {
        CAPTURE(secondGoesFirst);
        WritingRig rig;
        rig.cursorOn(1, 1);
        rig.app.workspace.togglePlay();
        rig.touch(1, 48);
        rig.touch(2, 52);
        rig.touch(3, 52);
        CHECK(rig.tracksHeard() == "1 2");
        if (secondGoesFirst) {
            const auto sent = rig.app.engine.commandsSent();
            rig.lift(3);
            CHECK(rig.app.engine.commandsSent() == sent);
            CHECK(rig.tracksHeard() == "1 2");
            rig.lift(2);
            CHECK(rig.tracksHeard() == "1");
        } else {
            rig.lift(2);
            CHECK(rig.tracksHeard() == "1 2");
            rig.lift(3);
            CHECK(rig.tracksHeard() == "1");
        }
        rig.lift(1);
        CHECK(rig.tracksHeard() == "");
        rig.app.workspace.togglePlay();
    }
}

TEST_CASE("while the song plays, a new chord does not take the track of an older held key")
{
    WritingRig rig;
    rig.cursorOn(1, 1);
    rig.app.workspace.togglePlay();
    rig.touch(1, 48);
    CHECK(rig.tracksHeard() == "1");
    rig.cursorOn(1, 2);
    rig.touch(2, 52);
    CHECK(rig.tracksHeard() == "1 2");
    rig.lift(2);
    rig.lift(1);
    CHECK(rig.tracksHeard() == "");
    rig.app.workspace.togglePlay();
}
