// The button Metro, on the page of the app.

#include "PageWithButtons.h"
#include "controls/ToolButton.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr float clearlyHeard = 0.1f;

struct Page : PageWithButtons {
    Page()
    {
        REQUIRE(workspace.openSong(makeNewSong()).ok()); // Without notes, so that only the click is heard.
        deliverMessages();
    }

    void press()
    {
        clickButton("Metronome");
        isOn = !isOn;
        CHECK(workspace.isMetronomeOn() == isOn);
        CHECK(button.getToggleState() == isOn);
    }

    ToolButton& button = find<ToolButton>(page, "Metronome");
    bool isOn = false;
};
} // namespace

TEST_CASE("Metro switches the click on and off, also while the song plays")
{
    Page rig;
    CHECK_FALSE(rig.button.getToggleState());
    rig.press();
    CHECK(rig.run(5 * Rig::framesPerStep) == 0.0f); // Nothing plays yet.

    rig.workspace.togglePlay();
    CHECK(rig.run(5 * Rig::framesPerStep) > clearlyHeard);
    rig.press();
    rig.runSteps(1);
    CHECK(rig.run(8 * Rig::framesPerStep) == 0.0f);
    rig.press();
    CHECK(rig.run(4 * Rig::framesPerStep) > clearlyHeard);
    CHECK(rig.workspace.isPlaying());
}

TEST_CASE("Metro changes nothing in the song, makes no Undo step, and stays on for the next song")
{
    Page rig;
    const auto before = rig.app.editor.snapshot();
    rig.press();
    CHECK(rig.app.editor.snapshot() == before);
    CHECK_FALSE(rig.app.editor.canUndo());

    REQUIRE(rig.workspace.openSong(makeNewSong()).ok());
    deliverMessages();
    CHECK(rig.button.getToggleState());
    rig.workspace.togglePlay();
    CHECK(rig.run(Rig::framesPerStep) > clearlyHeard);
}

TEST_CASE("Metro is off again when the app starts the next time")
{
    auto settings = std::make_unique<juce::PropertySet>();
    auto* stored = settings.get();
    Rig first{std::move(settings)};
    first.app.workspace.setMetronomeOn(true);
    auto kept = std::make_unique<juce::PropertySet>(*stored);
    Rig second{std::move(kept)};
    CHECK_FALSE(second.app.workspace.isMetronomeOn());
    second.app.workspace.togglePlay();
    CHECK(second.run(Rig::framesPerStep) == 0.0f);
}

TEST_CASE("when the engine has no room for it, Metro stays as it was and the page says so")
{
    Page rig;
    rig.fillQueue();
    rig.clickButton("Metronome");
    CHECK_FALSE(rig.workspace.isMetronomeOn());
    CHECK_FALSE(rig.button.getToggleState());
    CHECK(find<juce::Component>(rig.page, "Message").isVisible());
    rig.run(1);
    rig.press();
}
