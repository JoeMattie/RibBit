// The instrument row and the synth page in Instrument Track Lock Mode.

#include "SynthRig.h"
#include "controls/ControlsArea.h"
#include "core/edit/TrackLockCommands.h"

using namespace iconsequence;
using test::SynthRig;

namespace {

struct LockedPage : SynthRig {
    LockedPage()
    {
        put(0, 0, test::noteWith(60));
        workspace.tapSlot({0, 0});
        openPage();
        switchTo(switchTrackLockOn(makeNewSong().instruments.front()));
    }

    void switchTo(const Command& command)
    {
        REQUIRE(workspace.change(command));
        settle();
    }

    Workspace& workspace = app.workspace;
};

} // namespace

TEST_CASE("with Track Lock, the arrows go through the 16 instruments of the tracks, and there is no new one")
{
    LockedPage rig;
    auto& next = rig.inTitle("Next instrument");
    for (int number = 2; number <= trackCount; ++number) {
        REQUIRE(next.isEnabled());
        next.onClick();
        rig.settle();
        CHECK(rig.instrument.number().value() == number);
        CHECK(rig.workspace.cursor() == SlotPosition{number - 1, 0});
    }
    CHECK_FALSE(next.isEnabled());
    CHECK(rig.instrument.slotCount() == trackCount);
}

TEST_CASE("with Track Lock, Set Instrument and Copy are grey and say why")
{
    LockedPage rig;
    ControlsArea controls{rig.app};
    const auto buttons = {&test::buttonNamed(controls, "Set Instrument"), &rig.inTitle("Copy")};
    for (auto* button : buttons) {
        CHECK_FALSE(button->isEnabled());
        CHECK(button->getTooltip().startsWith("Instrument Track Lock Mode is on"));
    }
    const auto before = rig.app.editor.snapshot();
    rig.instrument.addCopy();
    CHECK(rig.app.editor.snapshot() == before);

    rig.switchTo(switchTrackLockOff());
    for (auto* button : buttons) {
        CHECK(button->isEnabled());
        CHECK_FALSE(button->getTooltip().contains("Track Lock"));
    }
}

TEST_CASE("with Track Lock, a tap on another track closes the list of sounds, and its instrument keeps its sound")
{
    LockedPage rig;
    rig.page->show(SynthPage::Shows::sounds);
    rig.workspace.tapSlot({0, 4});
    rig.settle();
    test::buttonNamed(*rig.page, "Edit"); // The same track, so the list is still there.
    rig.workspace.tapSlot({2, 0});
    rig.settle();
    CHECK(rig.instrument.number().value() == 3);
    CHECK(rig.tile("tune") != nullptr);
}
