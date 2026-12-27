// The button for half speed, on the page of the app.

#include "PageWithButtons.h"
#include "controls/ToolButton.h"
#include "core/edit/SongCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
struct Page : PageWithButtons {
    void press()
    {
        clickButton("Half speed");
        isOn = !isOn;
        CHECK(workspace.isAtHalfSpeed() == isOn);
        CHECK(button.getToggleState() == isOn);
    }

    int step() { return app.engine.playhead().position.step; }

    ToolButton& button = find<ToolButton>(page, "Half speed");
    bool isOn = false;
};
} // namespace

TEST_CASE("the button switches half speed on and off, also while the song plays")
{
    Page rig;
    CHECK_FALSE(rig.button.getToggleState());
    rig.workspace.togglePlay();
    rig.runSteps(2);
    rig.run(1);
    CHECK(rig.step() == 2);
    rig.press();
    rig.runSteps(4);
    CHECK(rig.step() == 4);
    rig.press();
    rig.runSteps(4);
    CHECK(rig.step() == 8);
    CHECK(rig.workspace.isPlaying());
}

TEST_CASE("half speed that is switched on before Play counts from the first step")
{
    Page rig;
    rig.press();
    rig.workspace.togglePlay();
    rig.runSteps(6);
    rig.run(1);
    CHECK(rig.step() == 3);
}

TEST_CASE("half speed changes nothing in the song, makes no Undo step, and stays on for the next song")
{
    Page rig;
    REQUIRE(rig.workspace.openSong(makeNewSong()).ok());
    deliverMessages();
    const auto before = rig.app.editor.snapshot();
    rig.press();
    CHECK(rig.app.editor.snapshot() == before);
    CHECK_FALSE(rig.app.editor.canUndo());

    REQUIRE(rig.workspace.openSong(makeNewSong()).ok());
    deliverMessages();
    CHECK(rig.button.getToggleState());
    rig.workspace.togglePlay();
    rig.runSteps(6);
    rig.run(1);
    CHECK(rig.step() == 3);
}

TEST_CASE("Tempo shows and changes the tempo of the song at half speed too")
{
    Page rig;
    rig.press();
    CHECK(rig.app.editor.song().tempo == Tempo{120});
    REQUIRE(rig.workspace.change(setTempo(Tempo{240})));
    rig.workspace.togglePlay();
    rig.runSteps(3); // At half of 240 beats per minute, a step is as long as one at 120.
    rig.run(1);
    CHECK(rig.step() == 3);
    CHECK(rig.app.editor.song().tempo == Tempo{240});
}

TEST_CASE("the app starts at full speed the next time")
{
    auto settings = std::make_unique<juce::PropertySet>();
    auto* stored = settings.get();
    Rig first{std::move(settings)};
    first.app.workspace.setHalfSpeed(true);
    auto kept = std::make_unique<juce::PropertySet>(*stored);
    Rig second{std::move(kept)};
    CHECK_FALSE(second.app.workspace.isAtHalfSpeed());
    second.app.workspace.togglePlay();
    second.runSteps(3);
    second.run(1);
    CHECK(second.app.engine.playhead().position.step == 3);
}

TEST_CASE("when the engine has no room for it, the speed stays as it was and the page says so")
{
    Page rig;
    rig.fillQueue();
    rig.clickButton("Half speed");
    CHECK_FALSE(rig.workspace.isAtHalfSpeed());
    CHECK_FALSE(rig.button.getToggleState());
    CHECK(find<juce::Component>(rig.page, "Message").isVisible());
    rig.run(1);
    rig.press();
}
