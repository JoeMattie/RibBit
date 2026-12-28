// What the Mixer and Volume do with an automation note that is only selected. ArmedNoteTest.cpp has the armed one.

#include "../HiddenWindow.h"
#include "FaderMouse.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "mixer/SongVolume.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotPosition place{5, 0}, another{5, 4}, empty{5, 8};

/// Two automation notes, and the first of them is selected.
struct SelectedMixer : MixerRig {
    SelectedMixer()
    {
        workspace.showSide(PatternSide::automation);
        putNote(place, {{"track.3.volume", 40.0}, {"track.1.mute", std::string{"on"}}, {"master.volume", 60.0}});
        putNote(another, {{"track.3.volume", 20.0}, {"master.volume", 30.0}});
        workspace.tapSlot(place);
        deliverChanges();
        REQUIRE_FALSE(workspace.isArmed());
        before = app.editor.song();
    }

    void putNote(SlotPosition slot, const ControlChanges& changes)
    {
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), slot, {.changes = changes})));
    }
    ControlValue changeAt(SlotPosition slot, const std::string& name) const
    {
        return workspace.shownAutomation().at(slot).changes.at(name);
    }
    /// The settings of the tracks and the Master are the ones from before.
    void checkSettingsStay() const
    {
        CHECK(app.editor.song().tracks == before.tracks);
        CHECK(app.editor.song().masterVolume == before.masterVolume);
    }

    Workspace& workspace = app.workspace;
    Song before;
};

} // namespace

TEST_CASE("the mixer shows what a selected note changes, and the song again when another slot is selected")
{
    SelectedMixer rig;
    CHECK(rig.fader("Track 3").volume().value() == 40);
    CHECK(rig.number("Track 3").getText() == "40%");
    CHECK(rig.fader("Track 4").volume().value() == startVolume);
    CHECK(rig.fader("Master").volume().value() == 60);
    CHECK(rig.button(1, "mute").getToggleState());
    CHECK(rig.app.editor.song() == rig.before);

    rig.workspace.tapSlot(empty);
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("faders and MUTE that a selected note changes go into the note, and the others into the song")
{
    SelectedMixer rig;
    FaderMouse{rig.fader("Track 3")}.turnWheel(1);
    CHECK(rig.changeAt(place, "track.3.volume") == ControlValue{41.0});
    rig.number("Master").setText("55", juce::sendNotificationSync);
    CHECK(rig.changeAt(place, "master.volume") == ControlValue{55.0});
    click(rig.board(), "Track 1 mute");
    CHECK(rig.changeAt(place, "track.1.mute") == ControlValue{std::string{"off"}});
    rig.checkSettingsStay();
    CHECK(rig.workspace.shownAutomation().at(place).changes.size() == 3);

    FaderMouse{rig.fader("Track 4")}.turnWheel(1);
    CHECK(rig.track(3) == startVolume + 1);
    click(rig.board(), "Track 2 mute");
    CHECK(rig.settings(1).mute);
    FaderMouse{rig.send(3, 1)}.drag(-105.0f); // No note can hold a send, so this never goes there.
    CHECK(rig.settings(2).sends[0] == Volume{50});
    CHECK(rig.workspace.shownAutomation().at(place).changes.size() == 3);
}

TEST_CASE("the rest of a drag of a fader goes nowhere when its note is not selected any more")
{
    const std::vector<std::pair<const char*, void (*)(Workspace&)>> endings{
        {"a step", [](Workspace& w) { w.stepForward(); }},
        {"another note with the same control", [](Workspace& w) { w.tapSlot(another); }},
        {"the other side", [](Workspace& w) { w.showSide(PatternSide::notes); }},
        {"the x in the list", [](Workspace& w) { w.takeOutOfNoteAtCursor(*ControlName::from("track.3.volume")); }},
    };
    for (const auto& [what, act] : endings) {
        CAPTURE(what);
        SelectedMixer rig;
        FaderMouse mouse{rig.fader("Track 3")};
        mouse.press(80);
        mouse.moveTo(100);
        REQUIRE(rig.changeAt(place, "track.3.volume") != ControlValue{40.0});
        act(rig.workspace);
        const Song now = rig.app.editor.song();
        mouse.moveTo(110); // Before the mixer has heard of it.
        rig.deliverChanges();
        mouse.moveTo(90);
        mouse.releaseAt(120);
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == now);
    }
}

TEST_CASE("a fader of the song stays in the hand while notes are selected that do not change it")
{
    SelectedMixer rig;
    FaderMouse mouse{rig.fader("Track 4")};
    mouse.press(80);
    mouse.moveTo(100);
    int last = rig.track(3);
    REQUIRE(last < startVolume);
    float at = 100;
    for (const auto slot : {empty, another}) {
        rig.workspace.tapSlot(slot);
        rig.deliverChanges();
        mouse.moveTo(at += 20);
        CHECK(rig.track(3) < last);
        last = rig.track(3);
    }
    mouse.release();
}

TEST_CASE("the wheel over a volume begins a new step to undo with each note")
{
    SelectedMixer rig;
    FaderMouse mouse{rig.fader("Track 3")};
    mouse.turnWheel(1);
    rig.workspace.tapSlot(another);
    mouse.turnWheel(1); // Right after it, before the pause that ends a run.
    CHECK(rig.changeAt(place, "track.3.volume") == ControlValue{41.0});
    CHECK(rig.changeAt(another, "track.3.volume") == ControlValue{21.0});
    rig.workspace.undo();
    CHECK(rig.changeAt(place, "track.3.volume") == ControlValue{41.0});
    CHECK(rig.changeAt(another, "track.3.volume") == ControlValue{20.0});
}

TEST_CASE("the small Volume slider shows the selected note and goes into it")
{
    SelectedMixer rig;
    SongVolume volume{rig.app};
    volume.setSize(195, look::size::touchTarget);
    auto& slider = find<juce::Slider>(volume, "Volume");
    CHECK(slider.getValue() == doctest::Approx(60));
    slider.setValue(50, juce::sendNotificationSync);
    CHECK(rig.changeAt(place, "master.volume") == ControlValue{50.0});
    rig.checkSettingsStay();
    rig.workspace.tapSlot(another);
    rig.deliverChanges();
    CHECK(slider.getValue() == doctest::Approx(30));
    rig.workspace.tapSlot(empty);
    rig.deliverChanges();
    CHECK(slider.getValue() == doctest::Approx(rig.master()));
}
