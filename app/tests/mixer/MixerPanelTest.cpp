#include "../Messages.h"
#include "../controls/Rig.h"
#include "FaderMouse.h"
#include "mixer/MixerPanel.h"

#include <chrono>
#include <thread>

using namespace iconsequence;
using mixer::VolumeFader;
using test::FaderMouse;

namespace {
// Lets the app's timers run for a while.
void wait(std::chrono::milliseconds time)
{
    const auto end = std::chrono::steady_clock::now() + time;
    while (std::chrono::steady_clock::now() < end) {
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
        test::deliverMessages();
    }
}

struct MixerRig : test::Rig {
    MixerRig()
    {
        panel->setSize(1248, 172); // What a large panel gives its content.
    }

    VolumeFader& fader(const juce::String& name) { return test::find<VolumeFader>(*panel, name + " volume"); }
    juce::Label& number(const juce::String& name) { return test::find<juce::Label>(*panel, name + " volume number"); }

    int track(int index) const { return app.editor.song().tracks[static_cast<std::size_t>(index)].volume.value(); }
    int master() const { return app.editor.song().masterVolume.value(); }

    // Each control shows what the song says, in both places.
    void checkThatThePanelShowsTheSong()
    {
        deliverChanges();
        for (int index = 0; index < trackCount; ++index) {
            const auto name = "Track " + juce::String(index + 1);
            CAPTURE(name);
            CHECK(fader(name).volume().value() == track(index));
            CHECK(number(name).getText() == juce::String(track(index)) + "%");
        }
        CHECK(fader("Master").volume().value() == master());
        CHECK(number("Master").getText() == juce::String(master()) + "%");
    }

    std::unique_ptr<MixerPanel> panel = std::make_unique<MixerPanel>(app);
};
} // namespace

TEST_CASE("a new song starts with the tracks at 80% and the master at 100%")
{
    MixerRig rig;
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.number("Track 1").getText() == "80%");
    CHECK(rig.number("Track 8").getText() == "80%");
    CHECK(rig.number("Master").getText() == "100%");
}

TEST_CASE("each fader changes its own volume and no other")
{
    for (int moved = 0; moved < trackCount; ++moved) {
        CAPTURE(moved);
        MixerRig rig;
        FaderMouse{rig.fader("Track " + juce::String(moved + 1))}.drag(500.0f);
        for (int index = 0; index < trackCount; ++index)
            CHECK(rig.track(index) == (index == moved ? 0 : 80));
        CHECK(rig.master() == 100);
        rig.checkThatThePanelShowsTheSong();
    }
    MixerRig rig;
    FaderMouse{rig.fader("Master")}.drag(500.0f);
    CHECK(rig.master() == 0);
    CHECK(rig.track(0) == 80);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("one drag is one step to undo, and the fader follows undo and redo")
{
    MixerRig rig;
    FaderMouse mouse{rig.fader("Track 3")};
    mouse.drag(40.0f);
    const int first = rig.track(2);
    CHECK(first < 80);
    mouse.drag(40.0f);
    const int second = rig.track(2);
    CHECK(second < first);

    rig.app.workspace.undo();
    CHECK(rig.track(2) == first);
    rig.checkThatThePanelShowsTheSong();
    rig.app.workspace.undo();
    CHECK(rig.track(2) == 80);
    rig.checkThatThePanelShowsTheSong();
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.app.workspace.redo();
    rig.app.workspace.redo();
    CHECK(rig.track(2) == second);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("a double-click is one step to undo")
{
    MixerRig rig;
    auto& number = rig.number("Track 1");
    number.setText("20", juce::sendNotificationSync);
    FaderMouse{rig.fader("Track 1")}.doubleClick();
    CHECK(rig.track(0) == 80);
    rig.app.workspace.undo();
    CHECK(rig.track(0) == 20);

    number.setText("30", juce::sendNotificationSync);
    rig.fader("Master").show(Volume{40});
    FaderMouse{rig.fader("Master")}.doubleClick();
    CHECK(rig.fader("Master").volume() == Volume{100});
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
    CHECK(rig.track(0) < 80);
    CHECK(rig.track(1) < rig.track(0));

    rig.app.workspace.undo();
    CHECK(rig.track(0) == 80);
    CHECK(rig.track(1) == 80);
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
    CHECK(rig.track(0) == 80);
}

TEST_CASE("turns of the wheel are one step to undo until there is a pause or another fader moves")
{
    MixerRig rig;
    FaderMouse one{rig.fader("Track 1")};
    FaderMouse two{rig.fader("Track 2")};
    one.turnWheel(-1);
    one.turnWheel(-1);
    two.turnWheel(-1);
    CHECK(rig.track(0) == 70);
    CHECK(rig.track(1) == 75);

    SUBCASE("another fader")
    {
        rig.app.workspace.undo();
        CHECK(rig.track(1) == 80);
        CHECK(rig.track(0) == 70);
        rig.app.workspace.undo();
        CHECK(rig.track(0) == 80);
    }
    SUBCASE("a pause")
    {
        wait(std::chrono::milliseconds{700});
        two.turnWheel(-1);
        CHECK(rig.track(1) == 70);
        rig.app.workspace.undo();
        CHECK(rig.track(1) == 75);
    }
    SUBCASE("a drag of the same fader")
    {
        two.drag(40.0f);
        rig.app.workspace.undo();
        CHECK(rig.track(1) == 75);
    }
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
    CHECK(rig.track(1) == 80);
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
    CHECK(editor->getText() == "80");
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
    CHECK(rig.track(0) < 80);
    REQUIRE(rig.app.editor.undo());
    CHECK(rig.track(0) == 80);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("dragging stays quick in a large song")
{
    MixerRig rig;
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (int number = 0; number < patternLimit; ++number)
        song.patterns.push_back({.id = patternWithNumber(number)});
    for (int place = 0; place < mostPositions; ++place)
        song.order.push_back(patternWithNumber(place % patternLimit));
    song.nextPatternId = patternWithNumber(patternLimit);
    REQUIRE(rig.app.editor.open(song).ok());
    rig.deliverChanges();

    constexpr int moves = 100;
    constexpr double oneScreenRefresh = 1000.0 / 60.0;
    FaderMouse mouse{rig.fader("Track 1")};
    const auto start = std::chrono::steady_clock::now();
    mouse.press(0.0f);
    for (int move = 0; move < moves; ++move) {
        mouse.moveTo(static_cast<float>(move % 2 == 0 ? 80 : 40));
        rig.deliverChanges();
    }
    mouse.release();
    const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
    MESSAGE("One move of a fader, with 100 patterns and 500 positions: ", time.count() / moves, " ms");
    CHECK(time.count() / moves < oneScreenRefresh);
}

TEST_CASE("another song shows its own volumes")
{
    MixerRig rig;
    Song song = makeNewSong();
    song.tracks[0].volume = Volume{5};
    song.tracks[7].volume = Volume{100};
    song.masterVolume = Volume{60};
    REQUIRE(rig.app.editor.open(song).ok());
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("every control has a name of its own, a tooltip, and room for a finger")
{
    MixerRig rig;
    juce::StringArray names;
    const auto check = [&](juce::Component& control, const juce::String& tooltip) {
        CAPTURE(control.getTitle());
        CHECK(control.getTitle().isNotEmpty());
        CHECK_FALSE(names.contains(control.getTitle()));
        names.add(control.getTitle());
        CHECK(tooltip.isNotEmpty());
        CHECK(control.getWidth() >= look::size::touchTarget);
        CHECK(control.getHeight() >= look::size::touchTarget);
        CHECK(rig.panel->getLocalBounds().contains(rig.panel->getLocalArea(&control, control.getLocalBounds())));
    };
    juce::StringArray strips{"Master"};
    for (int track = 1; track <= trackCount; ++track)
        strips.add("Track " + juce::String(track));
    for (const auto& strip : strips) {
        check(rig.fader(strip), rig.fader(strip).getTooltip());
        check(rig.number(strip), rig.number(strip).getTooltip());
    }
    CHECK(rig.fader("Master").getTextFromValue(100) == "100%");
}

TEST_CASE("under each track fader is room for the MUTE and SOLO buttons that will come")
{
    MixerRig rig;
    for (int track = 1; track <= trackCount; ++track) {
        CAPTURE(track);
        const auto& fader = rig.fader("Track " + juce::String(track));
        const auto* strip = fader.getParentComponent();
        CHECK(strip->getHeight() - fader.getBottom() >= look::size::touchTarget);
        CHECK(strip->getWidth() >= 2 * look::size::touchTarget + look::size::gap);
    }
}

TEST_CASE("the same height means the same volume on every fader")
{
    MixerRig rig;
    for (int track = 1; track <= trackCount; ++track)
        CHECK(rig.fader("Track " + juce::String(track)).travel() == rig.fader("Master").travel());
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

TEST_CASE("a track's volume is heard at once while the song plays")
{
    CHECK(loudnessAfter([](MixerRig& rig) { rig.number("Track 1").setText("40", juce::sendNotificationSync); }) ==
          doctest::Approx(0.5).epsilon(0.02));
    CHECK(loudnessAfter([](MixerRig& rig) { FaderMouse{rig.fader("Track 1")}.drag(500.0f); }) == 0.0f);
    CHECK(loudnessAfter([](MixerRig& rig) { FaderMouse{rig.fader("Track 2")}.drag(500.0f); }) == doctest::Approx(1.0));
}

// It may fail until the synth engine puts the master volume in the mix.
TEST_CASE("the master volume is heard at once while the song plays" * doctest::may_fail())
{
    CHECK(loudnessAfter([](MixerRig& rig) { FaderMouse{rig.fader("Master")}.drag(500.0f); }) == 0.0f);
}
