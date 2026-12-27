// The button for half speed, on the page of the app.

#include "PageWithButtons.h"
#include "controls/ToolButton.h"
#include "core/edit/SongCommands.h"

#include <algorithm>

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

    juce::Button& buttonThatSays(const juce::String& text)
    {
        const auto buttons = all<juce::Button>();
        const auto found = std::ranges::find(buttons, text, &juce::Button::getButtonText);
        REQUIRE(found != buttons.end());
        return **found;
    }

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

TEST_CASE("Play and Stop show half speed, also while the Mixer or the Synth page covers its button")
{
    Page rig;
    const auto playSays = [&](const char* title, const char* label) {
        auto& play = find<ToolButton>(rig.page, title);
        CHECK(play.getButtonText() == juce::String::fromUTF8(label));
        CHECK(play.getTooltip().contains(juce::String::fromUTF8("switch off ½ Speed")) == rig.isOn);
    };
    playSays("Play", "Play");
    rig.press();
    playSays("Play", "Play ½");
    const auto centreIn = [&](juce::Component& part) {
        return rig.page.getLocalPoint(&part, part.getLocalBounds().getCentre());
    };
    for (const char* panel : {"Mixer", "Edit"}) {
        CAPTURE(panel);
        auto& opens = rig.buttonThatSays(panel);
        rig.clickAt(opens, opens.getLocalBounds().toFloat().getCentre());
        REQUIRE(rig.isPanelOpen());
        CHECK(rig.page.getComponentAt(centreIn(rig.button)) != &rig.button);
        CHECK(rig.page.getComponentAt(centreIn(find(rig.page, "Play"))) == &find(rig.page, "Play"));
        playSays("Play", "Play ½");
        rig.clickButton("Play");
        playSays("Stop", "Stop ½");
        rig.clickButton("Stop");
        rig.type(juce::KeyPress::escapeKey);
        REQUIRE_FALSE(rig.isPanelOpen());
    }
    rig.clickButton("Play");
    rig.press();
    playSays("Stop", "Stop");
    rig.clickButton("Stop");
    playSays("Play", "Play");
}
