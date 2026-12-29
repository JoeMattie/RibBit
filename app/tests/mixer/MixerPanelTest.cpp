#include "../AtGitHub.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <limits>

using namespace iconsequence;
using mixer::VolumeFader;
using test::FaderMouse;
using test::letTimeGoBy;
using test::MixerRig;
using test::startVolume;
using test::waitInRealTime;

TEST_CASE("a new song starts with every track at its usual volume and the master at 100%")
{
    MixerRig rig;
    rig.checkThatThePanelShowsTheSong();
    for (int track = 1; track <= trackCount; ++track)
        CHECK(rig.number("Track " + juce::String(track)).getText() == juce::String(startVolume) + "%");
    CHECK(rig.number("Master").getText() == "100%");
}

TEST_CASE("each fader changes its own volume and no other")
{
    for (int moved = 0; moved < trackCount; ++moved) {
        CAPTURE(moved);
        MixerRig rig;
        FaderMouse{rig.fader("Track " + juce::String(moved + 1))}.drag(500.0f);
        for (int index = 0; index < trackCount; ++index)
            CHECK(rig.track(index) == (index == moved ? 0 : startVolume));
        CHECK(rig.master() == 100);
        rig.checkThatThePanelShowsTheSong();
    }
    MixerRig rig;
    FaderMouse{rig.fader("Master")}.drag(500.0f);
    CHECK(rig.master() == 0);
    CHECK(rig.track(0) == startVolume);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("one drag is one step to undo, and the fader follows undo and redo")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Track 3")};
    mouse.drag(40.0f);
    const int first = rig.track(2);
    CHECK(first < startVolume);
    mouse.drag(40.0f);
    const int second = rig.track(2);
    CHECK(second < first);

    rig.app.workspace.undo();
    CHECK(rig.track(2) == first);
    rig.checkThatThePanelShowsTheSong();
    rig.app.workspace.undo();
    CHECK(rig.track(2) == startVolume);
    rig.checkThatThePanelShowsTheSong();
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.app.workspace.redo();
    rig.app.workspace.redo();
    CHECK(rig.track(2) == second);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("one drag of the master is one step to undo")
{
    MixerRig rig;
    FaderMouse{rig.fader("Master")}.drag(40.0f);
    const int dragged = rig.master();
    CHECK(dragged < 100);

    rig.app.workspace.undo();
    CHECK(rig.master() == 100);
    rig.checkThatThePanelShowsTheSong();
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.app.workspace.redo();
    CHECK(rig.master() == dragged);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("undo while a fader is held sticks, until the fader is pressed again")
{
    for (const juce::String name : {"Track 1", "Master"})
        for (const bool movesOn : {false, true})
            for (const bool screenKnows : {false, true}) {
                CAPTURE(name);
                CAPTURE(movesOn);
                CAPTURE(screenKnows);
                MixerRig rig;
                auto& fader = rig.fader(name);
                const Volume usual = fader.volume();
                FaderMouse mouse{fader};
                mouse.press(40.0f);
                mouse.moveTo(80.0f);
                rig.app.workspace.undo();
                if (screenKnows)
                    rig.deliverChanges();
                if (movesOn)
                    mouse.moveTo(90.0f);
                mouse.release();
                rig.checkThatThePanelShowsTheSong();
                CHECK(fader.volume() == usual);
                CHECK_FALSE(rig.app.editor.canUndo());
                CHECK(rig.app.editor.canRedo());

                mouse.drag(40.0f);
                CHECK(fader.volume() < usual);
                rig.checkThatThePanelShowsTheSong();
            }
}

TEST_CASE("a double-click is one step to undo")
{
    MixerRig rig;
    auto& number = rig.number("Track 1");
    number.setText("20", juce::sendNotificationSync);
    FaderMouse{rig.fader("Track 1")}.doubleClick();
    CHECK(rig.track(0) == startVolume);
    rig.app.workspace.undo();
    CHECK(rig.track(0) == 20);

    rig.number("Master").setText("40", juce::sendNotificationSync);
    REQUIRE(rig.master() == 40);
    FaderMouse{rig.fader("Master")}.doubleClick();
    CHECK(rig.master() == 100);
    rig.checkThatThePanelShowsTheSong();
    rig.app.workspace.undo();
    CHECK(rig.master() == 40);
    CHECK(rig.track(0) == 20);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("two faders that are moved together are one step to undo")
{
    MixerRig rig;
    FaderMouse left{rig.fader("Track 1")};
    FaderMouse right{rig.fader("Track 2")};
    left.press(80.0f);
    right.press(80.0f);
    for (float y = 80.0f; y < 120.0f; y += 2.0f) {
        left.moveTo(y);
        right.moveTo(y);
    }
    left.release();
    right.moveTo(140.0f);
    right.release();
    CHECK(rig.track(0) < startVolume);
    CHECK(rig.track(1) < rig.track(0));

    rig.app.workspace.undo();
    CHECK(rig.track(0) == startVolume);
    CHECK(rig.track(1) == startVolume);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("another edit while a fader is held is a step of its own")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Track 1")};
    mouse.press(80.0f);
    mouse.moveTo(120.0f);
    const int held = rig.track(0);
    rig.app.workspace.change(setTempo(Tempo{150}));
    mouse.moveTo(140.0f);
    mouse.release();

    rig.app.workspace.undo();
    CHECK(rig.track(0) == held);
    CHECK(rig.app.editor.song().tempo == Tempo{150});
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song().tempo == Tempo{120});
    CHECK(rig.track(0) == held);
    rig.app.workspace.undo();
    CHECK(rig.track(0) == startVolume);
}

TEST_CASE("turns of the wheel are one step to undo until there is a pause or another fader moves")
{
    MixerRig rig;
    FaderMouse one{rig.fader("Track 1")};
    FaderMouse two{rig.fader("Track 2")};
    one.turnWheel(-1);
    one.turnWheel(-1);
    two.turnWheel(-1);
    CHECK(rig.track(0) == startVolume - 2);
    CHECK(rig.track(1) == startVolume - 1);

    SUBCASE("another fader")
    {
        rig.app.workspace.undo();
        CHECK(rig.track(1) == startVolume);
        CHECK(rig.track(0) == startVolume - 2);
        rig.app.workspace.undo();
        CHECK(rig.track(0) == startVolume);
    }
    SUBCASE("a pause")
    {
        waitInRealTime(700);
        two.turnWheel(-1);
        CHECK(rig.track(1) == startVolume - 2);
        rig.app.workspace.undo();
        CHECK(rig.track(1) == startVolume - 1);
    }
    SUBCASE("a drag of the same fader")
    {
        two.drag(40.0f);
        rig.app.workspace.undo();
        CHECK(rig.track(1) == startVolume - 1);
    }
}

TEST_CASE("late wheel events after undo leave the volume and redo alone")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Track 1")};
    mouse.turnWheel(-1);
    REQUIRE(rig.track(0) == startVolume - 1);
    rig.app.workspace.undo();
    REQUIRE(rig.track(0) == startVolume);
    for (int event = 0; event < 4; ++event)
        mouse.swipeInertial(-1);
    CHECK(rig.track(0) == startVolume);
    rig.checkThatThePanelShowsTheSong();
    rig.app.workspace.redo();
    CHECK(rig.track(0) == startVolume - 1);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("right after Undo, a key, the wheel and a press start from the song and not from what the page still shows")
{
    struct Way {
        const char* name;
        std::function<void(VolumeFader&)> change;
        int difference;
    };
    const std::vector<Way> ways{
        {"arrow key up", [](VolumeFader& fader) { fader.keyPressed(juce::KeyPress{juce::KeyPress::upKey}); }, 1},
        {"arrow key down", [](VolumeFader& fader) { fader.keyPressed(juce::KeyPress{juce::KeyPress::downKey}); }, -1},
        {"wheel up", [](VolumeFader& fader) { FaderMouse{fader}.turnWheel(1); }, 1},
        {"wheel down", [](VolumeFader& fader) { FaderMouse{fader}.turnWheel(-1); }, -1},
        {"double-click", [](VolumeFader& fader) { FaderMouse{fader}.doubleClick(); }, startVolume - 70},
        {"drag to the top", [](VolumeFader& fader) { FaderMouse{fader}.drag(-500.0f); }, 30},
    };
    for (const Way& way : ways)
        for (const bool pageKnows : {false, true}) {
            CAPTURE(way.name);
            CAPTURE(pageKnows);
            MixerRig rig;
            rig.app.workspace.change(setTrackVolume(0, Volume{70}));
            rig.app.workspace.change(setTrackVolume(0, Volume{40}));
            rig.checkThatThePanelShowsTheSong();
            rig.app.workspace.undo();
            if (pageKnows)
                rig.deliverChanges();

            way.change(rig.fader("Track 1"));
            CHECK(rig.track(0) == 70 + way.difference);
            rig.checkThatThePanelShowsTheSong();
            rig.app.workspace.undo();
            CHECK(rig.track(0) == 70);
        }
}

TEST_CASE("a typed number just before a turn of the wheel is a step of its own")
{
    MixerRig rig;
    auto& number = rig.number("Track 1");
    FaderMouse mouse{rig.fader("Track 1")};
    number.setText("35", juce::sendNotificationSync);
    mouse.turnWheel(1);
    CHECK(rig.track(0) == 36);
    rig.app.workspace.undo();
    CHECK(rig.track(0) == 35);
    rig.app.workspace.undo();
    CHECK(rig.track(0) == startVolume);
}

TEST_CASE("a turn of the wheel just before a typed number is a step of its own")
{
    MixerRig rig;
    auto& number = rig.number("Track 1");
    FaderMouse mouse{rig.fader("Track 1")};
    mouse.turnWheel(-1);
    CHECK(rig.track(0) == startVolume - 1);
    number.setText("35", juce::sendNotificationSync);
    CHECK(rig.track(0) == 35);
    rig.app.workspace.undo();
    CHECK(rig.track(0) == startVolume - 1);
    rig.app.workspace.undo();
    CHECK(rig.track(0) == startVolume);
}

TEST_CASE("a number that is typed while another fader is held is a step of its own")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Track 2")};
    mouse.press(40.0f);
    mouse.moveTo(60.0f);
    const int first = rig.track(1);
    REQUIRE(first < startVolume);
    rig.number("Track 1").setText("35", juce::sendNotificationSync);
    mouse.moveTo(80.0f);
    mouse.release();
    CHECK(rig.track(0) == 35);
    CHECK(rig.track(1) < first);

    rig.app.workspace.undo();
    CHECK(rig.track(1) == first);
    CHECK(rig.track(0) == 35);
    rig.app.workspace.undo();
    CHECK(rig.track(1) == first);
    CHECK(rig.track(0) == startVolume);
    rig.app.workspace.undo();
    CHECK(rig.track(1) == startVolume);
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("typing the same number makes no undo step, and does not split the drag of another fader")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Track 2")};
    mouse.press(40.0f);
    mouse.moveTo(60.0f);
    rig.number("Track 1").setText(juce::String(startVolume), juce::sendNotificationSync);
    CHECK(rig.track(0) == startVolume);
    CHECK(rig.number("Track 1").getText() == juce::String(startVolume) + "%");
    mouse.moveTo(80.0f);
    mouse.release();
    rig.app.workspace.undo();
    CHECK(rig.track(1) == startVolume);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the panel may close while a fader is held")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Track 1")};
    mouse.press(80.0f);
    mouse.moveTo(120.0f);
    const int held = rig.track(0);
    rig.panel.reset();
    rig.app.workspace.change(setTrackVolume(1, Volume{10}));

    rig.app.workspace.undo();
    CHECK(rig.track(1) == startVolume);
    CHECK(rig.track(0) == held);
}

TEST_CASE("a number can be typed")
{
    MixerRig rig;
    auto& number = rig.number("Track 4");
    const auto type = [&](const char* text) { number.setText(text, juce::sendNotificationSync); };

    type("35");
    CHECK(rig.track(3) == 35);
    CHECK(number.getText() == "35%");
    type("250");
    CHECK(rig.track(3) == 100);
    CHECK(number.getText() == "100%");
    type("0");
    CHECK(rig.track(3) == 0);
    for (const char* nonsense : {"", "loud", "-5"}) {
        CAPTURE(nonsense);
        type(nonsense);
        CHECK(rig.track(3) == 0);
        CHECK(number.getText() == "0%");
    }
}

// JUCE complains here that the field cannot get the keyboard. There is no window in a test.
TEST_CASE("the field for typing starts with the plain number and takes digits only")
{
    MixerRig rig;
    auto& number = rig.number("Track 4");
    CHECK(number.isEditableOnSingleClick());
    number.showEditor();
    auto* editor = number.getCurrentTextEditor();
    REQUIRE(editor != nullptr);
    CHECK(editor->getText() == juce::String(startVolume));
    editor->insertTextAtCaret("x6.4%");
    CHECK(editor->getText() == "64");

    number.hideEditor(false);
    CHECK(rig.track(3) == 64);
    CHECK(number.getText() == "64%");
}

TEST_CASE("a movement that arrives with the release belongs to the same undo step")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Track 1")};
    mouse.press(40.0f);
    mouse.moveTo(60.0f);
    mouse.releaseAt(80.0f);
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.track(0) < startVolume);
    REQUIRE(rig.app.editor.undo());
    CHECK(rig.track(0) == startVolume);
    CHECK_FALSE(rig.app.editor.canUndo());
}

// The best round counts, because other programs can slow down the rest. The computers at GitHub differ too much for a
// limit.
TEST_CASE("dragging stays quick in a large song")
{
    MixerRig rig;
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (int number = 0; number < mostPatterns; ++number)
        song.patterns.push_back({.id = patternWithNumber(number)});
    for (int place = 0; place < mostOrderEntries; ++place) {
        auto& column = song.order.emplace_back();
        for (int row = 0; row < rowCount; ++row)
            column.at(row) = patternWithNumber((place * rowCount + row) % mostPatterns);
    }
    REQUIRE(rig.app.editor.open(song).ok());
    rig.deliverChanges();

    constexpr int rounds = 5, moves = 20;
    constexpr double oneScreenRefresh = 1000.0 / 60.0;
    FaderMouse mouse{rig.fader("Track 1")};
    auto bestRound = std::numeric_limits<double>::max();
    int changes = 0;
    mouse.press(0.0f);
    for (int round = 0; round < rounds; ++round) {
        const auto start = std::chrono::steady_clock::now();
        for (int move = 0; move < moves; ++move) {
            const int before = rig.track(0);
            mouse.moveTo(static_cast<float>(move % 2 == 0 ? 80 : 40));
            rig.deliverChanges();
            changes += rig.track(0) != before ? 1 : 0;
        }
        const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
        bestRound = std::min(bestRound, time.count() / moves);
    }
    mouse.release();
    CHECK(changes == rounds * moves); // A round without a change would always be the best one.
    MESSAGE("One move of a fader, with 1,000 patterns and 500 columns: ", bestRound, " ms");
    if (test::isAtGitHub())
        std::cout << "Found out: one move of a fader takes " << bestRound << " ms, with no limit here" << std::endl;
    else
        CHECK(bestRound < oneScreenRefresh);
}

namespace {
Song songWithItsOwnVolumes()
{
    Song song = songWithFourPatterns();
    song.tracks[0].volume = Volume{5};
    song.tracks[7].volume = Volume{100};
    song.masterVolume = Volume{60};
    return song;
}
} // namespace

TEST_CASE("the panel shows the song that is open, whether it opens before or after the panel")
{
    MixerRig rig;
    REQUIRE(rig.app.workspace.openSong(songWithItsOwnVolumes()).ok());
    SUBCASE("before")
    {
        rig.panel = std::make_unique<MixerPanel>(rig.app, rig.positions);
    }
    SUBCASE("after") {}
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.number("Track 1").getText() == "5%");
    CHECK(rig.number("Track 2").getText() == juce::String(startVolume) + "%");
    CHECK(rig.number("Track 8").getText() == "100%");
    CHECK(rig.number("Master").getText() == "60%");
}

TEST_CASE("a song that opens while a fader is held keeps its own volumes")
{
    MixerRig rig;
    for (const juce::String name : {"Track 1", "Master"}) {
        CAPTURE(name);
        REQUIRE(rig.app.workspace.openSong(makeNewSong()).ok());
        rig.deliverChanges();
        FaderMouse mouse{rig.fader(name)};
        mouse.press(40.0f);
        mouse.moveTo(80.0f);
        REQUIRE(rig.app.workspace.openSong(songWithItsOwnVolumes()).ok());
        mouse.moveTo(90.0f);
        mouse.release();
        CHECK(rig.track(0) == 5);
        CHECK(rig.master() == 60);
        CHECK_FALSE(rig.app.editor.canUndo());
        rig.checkThatThePanelShowsTheSong();
    }
}

TEST_CASE("a hand that holds a fader does not change another song, even one with the same volumes")
{
    for (const juce::String name : {"Track 1", "Master"})
        for (const bool wasMoved : {false, true})
            for (const bool pageKnows : {false, true}) {
                CAPTURE(name);
                CAPTURE(wasMoved);
                CAPTURE(pageKnows);
                MixerRig rig;
                auto& fader = rig.fader(name);
                FaderMouse mouse{fader};
                mouse.press(40.0f);
                if (wasMoved)
                    mouse.moveTo(60.0f);
                Song other = makeNewSong();
                other.tracks = rig.app.editor.song().tracks;
                other.masterVolume = rig.app.editor.song().masterVolume;
                REQUIRE(rig.app.workspace.openSong(other).ok());
                if (pageKnows)
                    rig.deliverChanges();
                mouse.moveTo(90.0f);
                mouse.release();
                CHECK(rig.app.editor.song() == other);
                CHECK_FALSE(rig.app.editor.canUndo());
                rig.checkThatThePanelShowsTheSong();

                const Volume before = fader.volume();
                mouse.drag(40.0f); // The next press is meant for this song.
                CHECK(fader.volume() < before);
                rig.checkThatThePanelShowsTheSong();
                rig.app.workspace.undo();
                CHECK(rig.app.editor.song() == other);
            }
}

TEST_CASE("a number that is being typed does not change another song, even one with the same volumes")
{
    for (const juce::String name : {"Track 1", "Master"})
        for (const bool pageKnows : {false, true}) {
            CAPTURE(name);
            CAPTURE(pageKnows);
            MixerRig rig;
            auto& number = rig.number(name);
            const auto type = [&number] {
                number.showEditor();
                REQUIRE(number.getCurrentTextEditor() != nullptr);
                number.getCurrentTextEditor()->setText("35");
            };
            type();
            const Song other = makeNewSong();
            REQUIRE(rig.app.workspace.openSong(other).ok());
            if (pageKnows)
                rig.deliverChanges();
            CHECK(number.isBeingEdited() == !pageKnows);
            number.hideEditor(false); // What a click elsewhere does.
            CHECK(rig.app.editor.song() == other);
            CHECK_FALSE(rig.app.editor.canUndo());
            rig.checkThatThePanelShowsTheSong();

            type(); // This one is meant for the song.
            number.hideEditor(false);
            CHECK((name == "Master" ? rig.master() : rig.track(0)) == 35);
            rig.checkThatThePanelShowsTheSong();
        }
}

TEST_CASE("a number that is being typed is dropped when the amount changes elsewhere")
{
    MixerRig rig;
    auto& number = rig.number("Track 1");
    number.showEditor();
    REQUIRE(number.getCurrentTextEditor() != nullptr);
    number.getCurrentTextEditor()->setText("35");

    SUBCASE("another song")
    {
        REQUIRE(rig.app.workspace.openSong(songWithItsOwnVolumes()).ok());
    }
    SUBCASE("an edit that the page has not heard of yet")
    {
        REQUIRE(rig.app.workspace.change(setTrackVolume(0, Volume{50})));
        number.hideEditor(false);
    }
    const int changed = rig.track(0);
    CHECK(changed != 35);
    rig.checkThatThePanelShowsTheSong();
    CHECK_FALSE(number.isBeingEdited());
    number.hideEditor(false); // What a click elsewhere does.
    CHECK(rig.track(0) == changed);
}

TEST_CASE("typing goes on while something else in the song changes")
{
    MixerRig rig;
    auto& number = rig.number("Track 1");
    number.showEditor();
    REQUIRE(number.getCurrentTextEditor() != nullptr);
    number.getCurrentTextEditor()->setText("35");
    REQUIRE(rig.app.workspace.change(setTrackVolume(1, Volume{10})));
    rig.deliverChanges();
    REQUIRE(number.isBeingEdited());
    number.hideEditor(false);
    CHECK(rig.track(0) == 35);
}

TEST_CASE("every control has a name of its own and a tooltip, and as much room for a finger as 21 strips leave")
{
    MixerRig rig;
    juce::StringArray names;
    const auto check = [&](juce::Component& control, const juce::String& tooltip,
                           int narrowest) {
        CAPTURE(control.getTitle());
        CHECK(control.getTitle().isNotEmpty());
        CHECK_FALSE(names.contains(control.getTitle()));
        names.add(control.getTitle());
        CHECK(tooltip.isNotEmpty());
        CHECK(control.getWidth() >= narrowest);
        CHECK(control.getHeight() >= look::size::touchTarget);
        CHECK(rig.board().getLocalBounds().contains(rig.board().getLocalArea(&control, control.getLocalBounds())));
    };
    juce::StringArray strips{"Master"};
    for (int track = 1; track <= trackCount; ++track)
        strips.add("Track " + juce::String(track));
    for (const char* tracks : {"1-4", "5-8", "9-12", "13-16"})
        strips.add("Tracks " + juce::String(tracks));
    for (const auto& strip : strips) {
        check(rig.fader(strip), rig.fader(strip).getTooltip(), strip.startsWith("Track ") ? 17 : 18);
        check(rig.number(strip), rig.number(strip).getTooltip(), 36);
        if (strip == "Master")
            continue;
        for (const char* name : {"mute", "solo"}) {
            auto& button = rig.button(strip, name);
            check(button, button.getTooltip(), 38);
            CHECK(button.getHeight() >= 51);
            CHECK(look::drawnPart(button).getWidth() == 36);
            CHECK(look::drawnPart(button).getHeight() == look::size::touchTarget);
        }
    }
    CHECK(rig.fader("Master").getTextFromValue(100) == "100%");
}

TEST_CASE("the same height means the same volume on every fader")
{
    MixerRig rig;
    for (int track = 1; track <= trackCount; ++track)
        CHECK(rig.fader("Track " + juce::String(track)).travel() == rig.fader("Master").travel());
    for (const char* tracks : {"1-4", "5-8", "9-12", "13-16"})
        CHECK(rig.fader("Tracks " + juce::String(tracks)).travel() == rig.fader("Master").travel());
}

namespace {
// How loud a long note is after this change was made while it sounded, compared with the same note without it.
float loudnessAfter(const std::function<void(MixerRig&)>& change)
{
    const auto play = [](const std::function<void(MixerRig&)>& changeWhilePlaying) {
        MixerRig rig;
        rig.put(0, 0, test::noteWith(60));
        rig.app.workspace.togglePlay();
        CHECK(rig.run(4000) > 0);
        changeWhilePlaying(rig);
        rig.run(4800); // 100 ms, more than the change is smoothed over.
        return rig.run(4800);
    };
    return play(change) / play([](MixerRig&) {});
}
} // namespace

TEST_CASE("the meters move with what is heard, and MUTE empties that of its track")
{
    MixerRig rig;
    rig.put(0, 0, test::noteWith(60));
    const auto letItPlay = [&](int times) {
        for (int time = 0; time < times; ++time) {
            rig.run(4800);
            letTimeGoBy(100);
        }
    };
    letItPlay(1);
    CHECK(rig.fader("Track 1").level() == 0.0f);
    CHECK(rig.fader("Master").level() == 0.0f);

    rig.app.workspace.togglePlay();
    letItPlay(2);
    CHECK(rig.fader("Track 1").level() > 0.03f);
    CHECK(rig.fader("Track 1").level() <= static_cast<float>(startVolume) / 100);
    CHECK(rig.fader("Track 2").level() == 0.0f);
    CHECK(rig.fader("Master").level() > 0.0f);

    rig.button(1, "mute").onClick();
    letItPlay(30);
    CHECK(rig.fader("Track 1").level() == 0.0f);
    CHECK(rig.fader("Master").level() == 0.0f);
}

TEST_CASE("a Mixer that opens again shows nothing of what was heard while it was closed")
{
    MixerRig rig;
    rig.put(0, 0, test::noteWith(60));
    const auto letItPlay = [&](int times) {
        for (int time = 0; time < times; ++time) {
            rig.run(4800);
            letTimeGoBy(100);
        }
    };
    rig.app.workspace.togglePlay();
    letItPlay(2);
    REQUIRE(rig.fader("Track 1").level() > 0.03f);
    rig.panel.reset();
    letItPlay(2);
    rig.app.workspace.togglePlay();
    letItPlay(30);

    rig.panel = std::make_unique<MixerPanel>(rig.app, rig.positions);
    for (int time = 0; time < 5; ++time) {
        letItPlay(1);
        CHECK(rig.fader("Track 1").level() == 0.0f);
        CHECK(rig.fader("Master").level() == 0.0f);
    }
}

TEST_CASE("a track's volume is heard at once while the song plays")
{
    CHECK(loudnessAfter([](MixerRig& rig) { rig.number("Track 1").setText("40", juce::sendNotificationSync); }) ==
          doctest::Approx(40.0 / startVolume).epsilon(0.02));
    CHECK(loudnessAfter([](MixerRig& rig) { FaderMouse{rig.fader("Track 1")}.drag(500.0f); }) == 0.0f);
    CHECK(loudnessAfter([](MixerRig& rig) { FaderMouse{rig.fader("Track 2")}.drag(500.0f); }) == doctest::Approx(1.0));
}

TEST_CASE("the master volume is heard at once while the song plays")
{
    const auto typed = [](const char* amount) {
        return [amount](MixerRig& rig) { rig.number("Master").setText(amount, juce::sendNotificationSync); };
    };
    CHECK(loudnessAfter(typed("100")) == doctest::Approx(1.0));
    CHECK(loudnessAfter(typed("50")) == doctest::Approx(0.5).epsilon(0.02));
    CHECK(loudnessAfter(typed("0")) == 0.0f);
    CHECK(loudnessAfter([](MixerRig& rig) { FaderMouse{rig.fader("Master")}.drag(500.0f); }) == 0.0f);
}

TEST_CASE("a fader that is still held is heard at once, in a straight line over 20 ms")
{
    constexpr int smoothing = 960; // 20 ms.
    constexpr int lookAhead = 96;  // The 2 ms by which the limiter delays everything.
    for (const juce::String name : {"Track 1", "Master"}) {
        CAPTURE(name);
        MixerRig moved, untouched;
        for (auto* rig : {&moved, &untouched}) {
            rig->put(0, 0, test::noteWith(60));
            rig->app.workspace.togglePlay();
            CHECK(rig->run(4000) > 0);
        }
        auto& fader = moved.fader(name);
        const float before = static_cast<float>(fader.volume().value());
        FaderMouse mouse{fader};
        mouse.press(40.0f);
        mouse.moveTo(80.0f);
        const float share = static_cast<float>(fader.volume().value()) / before;
        CHECK(share < 0.7f);

        const auto heard = moved.record(4 * smoothing);
        const auto otherwise = untouched.record(4 * smoothing);
        float furthestOff = 0;
        for (int frame = 0; frame < static_cast<int>(heard.size()); ++frame) {
            const float way = juce::jlimit(0.0f, 1.0f, static_cast<float>(frame - lookAhead + 1) / smoothing);
            const auto index = static_cast<std::size_t>(frame);
            furthestOff =
                std::max(furthestOff, std::abs(heard[index] - (1.0f + way * (share - 1.0f)) * otherwise[index]));
        }
        CHECK(furthestOff < 0.0001f);
        mouse.release();
    }
}
