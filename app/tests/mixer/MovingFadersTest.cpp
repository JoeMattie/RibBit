// The Mixer while the song plays: its faders, MUTE and SOLO show what automation makes of them.

#include "../HiddenWindow.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Track 3 stands at 80% in the song and the Master at 90%. An automation note on step 3 makes 40% and 60% of them and
/// mutes track 1, and one on step 7 makes 20% of track 3.
struct PlayingMixer : MixerRig {
    PlayingMixer()
    {
        put(0, 0, noteWith(60));
        REQUIRE(workspace.moveControl(*ControlName::from("track.3.volume"), 80.0));
        REQUIRE(workspace.moveControl(*ControlName::from("master.volume"), 90.0));
        putNote(2, {{"track.3.volume", 40.0}, {"master.volume", 60.0}, {"track.1.mute", std::string{"on"}}});
        putNote(6, {{"track.3.volume", 20.0}});
        deliverChanges();
        before = app.editor.song();
    }

    void putNote(int step, const ControlChanges& changes, bool glide = false)
    {
        const SlotPosition slot{0, step};
        const AutomationNote note{.changes = changes, .glide = glide};
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, note)));
    }

    /// Plays on to this place, which counts from 0, with 60 screen refreshes in a second.
    void playTo(double step)
    {
        constexpr int framesPerRefresh = 800;
        if (!workspace.isPlaying())
            workspace.togglePlay();
        while (played < step * framesPerStep) {
            const int frames = std::min(framesPerRefresh, static_cast<int>(step * framesPerStep) - played);
            run(frames);
            played += frames;
        }
        deliverChanges();
    }

    int shown(const juce::String& name)
    {
        const int amount = fader(name).volume().value();
        CHECK(number(name).getText() == juce::String(amount) + "%");
        return amount;
    }
    bool isChangedInPlay(const char* name) const { return workspace.isChangedInPlay(*ControlName::from(name)); }

    Workspace& workspace = app.workspace;
    Song before;
    int played = 0;
};

} // namespace

TEST_CASE("while the song plays, the mixer shows what is heard, and after Stop what the song has")
{
    PlayingMixer rig;
    rig.playTo(1.5);
    rig.checkThatThePanelShowsTheSong();
    rig.playTo(2.5);
    CHECK(rig.shown("Track 3") == 40);
    CHECK(rig.shown("Master") == 60);
    CHECK(rig.shown("Track 4") == startVolume);
    CHECK(rig.button(1, "mute").getToggleState());
    CHECK(rig.sign(1).isVisible());
    CHECK_FALSE(rig.button(2, "mute").getToggleState());
    rig.playTo(6.5);
    CHECK(rig.shown("Track 3") == 20);
    CHECK(rig.app.editor.song() == rig.before);
    rig.workspace.togglePlay();
    rig.run(480);
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("with Glide, a fader moves along with the slide")
{
    PlayingMixer rig;
    rig.putNote(6, {{"track.3.volume", 100.0}}, true);
    rig.playTo(2.5);
    int last = rig.shown("Track 3");
    for (const double step : {3.5, 4.5, 5.5}) {
        rig.playTo(step);
        CHECK(rig.shown("Track 3") > last);
        last = rig.shown("Track 3");
    }
    CHECK(last < 100);
}

TEST_CASE("the first notch of a fader begins at the number on the screen, and one Undo brings back that of the song")
{
    PlayingMixer rig;
    rig.playTo(2.5);
    FaderMouse{rig.fader("Track 3")}.turnWheel(1);
    CHECK(rig.track(2) == 41);
    CHECK(rig.shown("Track 3") == 41);
    CHECK(rig.fader("Master").keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    CHECK(rig.master() == 59);
    rig.playTo(3.5);
    CHECK(rig.shown("Track 3") == 41);
    CHECK(rig.shown("Master") == 59);
    CHECK_FALSE(rig.isChangedInPlay("track.3.volume"));
    CHECK_FALSE(rig.isChangedInPlay("master.volume"));
    rig.waitForTimers(600);
    rig.workspace.undo();
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
    rig.playTo(4.5);
    CHECK(rig.shown("Track 3") == 80);
    rig.playTo(6.5);
    CHECK(rig.shown("Track 3") == 20);
}

TEST_CASE("a fader that is held stays with the hand when the next automation note comes")
{
    PlayingMixer rig;
    rig.playTo(5.5);
    FaderMouse mouse{rig.fader("Track 3")};
    mouse.press(80);
    SUBCASE("before the first movement")
    {
        rig.playTo(6.5);
        CHECK(rig.shown("Track 3") == 40);
        CHECK(rig.app.editor.song() == rig.before);
        const auto still = std::make_unique<MixerRig>(); // The same hand on a fader that stands at 40% in its song.
        REQUIRE(still->app.workspace.moveControl(*ControlName::from("track.3.volume"), 40.0));
        still->deliverChanges();
        FaderMouse other{still->fader("Track 3")};
        other.press(80);
        for (const float place : {75.0f, 60.0f, 80.0f}) {
            CAPTURE(place);
            mouse.moveTo(place);
            other.moveTo(place);
            CHECK(rig.shown("Track 3") == still->track(2));
        }
        CHECK(rig.track(2) == still->track(2));
        mouse.release();
    }
    SUBCASE("and after it")
    {
        mouse.moveTo(70);
        const int first = rig.track(2);
        CHECK(first > 40);
        rig.playTo(6.5);
        CHECK(rig.isChangedInPlay("track.3.volume"));
        CHECK(rig.shown("Track 3") == first);
        CHECK(rig.track(2) == first);
        mouse.moveTo(60);
        CHECK(rig.track(2) > first);
        const int second = rig.track(2);
        rig.playTo(7.5);
        CHECK(rig.shown("Track 3") == second);
        CHECK_FALSE(rig.isChangedInPlay("track.3.volume"));
        mouse.release();
        rig.playTo(8.5);
        CHECK(rig.shown("Track 3") == second);
    }
    SUBCASE("and shows what is heard once it is let go")
    {
        rig.playTo(6.5);
        mouse.release();
        rig.playTo(6.6);
        CHECK(rig.shown("Track 3") == 20);
        CHECK(rig.app.editor.song() == rig.before);
        return;
    }
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("Escape during a drag brings back the volume of the song, and changes nothing before the first movement")
{
    for (const bool hasMoved : {false, true}) {
        CAPTURE(hasMoved);
        const auto rig = std::make_unique<PlayingMixer>();
        HiddenWindow window{rig->board()};
        rig->playTo(2.5);
        FaderMouse mouse{rig->fader("Track 3")};
        mouse.press(80);
        if (hasMoved)
            mouse.moveTo(60);
        rig->playTo(3); // Long enough to be heard.
        CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
        mouse.releaseAt(50);
        rig->playTo(3.5);
        CHECK(rig->app.editor.song() == rig->before);
        CHECK(rig->shown("Track 3") == (hasMoved ? 80 : 40));
        CHECK(rig->isChangedInPlay("track.3.volume") == !hasMoved);
    }
}

TEST_CASE("a typed volume is simply that number, also the one on the screen")
{
    const std::vector<std::pair<juce::String, int>> cases{{"55", 55}, {"40", 40}, {"80", 80}, {"", 20}};
    for (const auto& [typed, wanted] : cases) {
        CAPTURE(typed);
        const auto rig = std::make_unique<PlayingMixer>();
        rig->playTo(5.5);
        auto& number = rig->number("Track 3");
        number.showEditor();
        REQUIRE(number.getCurrentTextEditor() != nullptr);
        rig->playTo(6.5); // The field stays open.
        REQUIRE(number.getCurrentTextEditor() != nullptr);
        if (typed.isNotEmpty())
            number.getCurrentTextEditor()->insertTextAtCaret(typed);
        number.hideEditor(false);
        CHECK(rig->track(2) == (typed.isEmpty() ? 80 : wanted));
        rig->playTo(6.9);
        CHECK(rig->shown("Track 3") == wanted);
        CHECK(rig->isChangedInPlay("track.3.volume") == typed.isEmpty());
    }
}

TEST_CASE("MUTE that automation has switched on goes off with a click, and the song stays as it is")
{
    PlayingMixer rig;
    rig.playTo(2.5);
    REQUIRE(rig.button(1, "mute").getToggleState());
    click(rig.board(), "Track 1 mute");
    CHECK_FALSE(rig.button(1, "mute").getToggleState());
    rig.playTo(3.5);
    CHECK_FALSE(rig.button(1, "mute").getToggleState());
    CHECK_FALSE(rig.isChangedInPlay("track.1.mute"));
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("MUTE or SOLO that is held stays as it was at the press, and the release switches the other way from there")
{
    for (const char* name : {"mute", "solo"})
        for (const bool isClick : {true, false}) { // Or else it is let go beside the button.
            CAPTURE(name);
            CAPTURE(isClick);
            const auto rig = std::make_unique<PlayingMixer>();
            const auto control = std::string{"track.1."} + name;
            rig->putNote(2, {{control, std::string{"on"}}});
            rig->deliverChanges();
            const Song before = rig->app.editor.song();
            HiddenWindow window{rig->board()};
            auto& button = rig->button(1, name);
            rig->playTo(1.5);
            window.press(button, 1'000'000);
            rig->playTo(2.5);
            CHECK(rig->isChangedInPlay(control.c_str()));
            CHECK_FALSE(button.getToggleState());
            const juce::Point end{0, isClick ? 0 : 200};
            window.dragTo(button, (button.getLocalBounds().getCentre() + end).toFloat(), 1'000'400);
            window.release(button, 1'000'500, end);
            rig->playTo(2.6);
            CHECK(button.getToggleState()); // From the click, or as it is heard.
            CHECK((rig->app.editor.song() == before) == !isClick);
            if (isClick) {
                CHECK((name == std::string{"mute"} ? rig->settings(0).mute : rig->settings(0).solo));
                rig->workspace.undo();
                CHECK(rig->app.editor.song() == before);
            }
        }
}
