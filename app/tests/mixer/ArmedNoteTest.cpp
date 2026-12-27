#include "FaderMouse.h"
#include "MixerRig.h"
#include "mixer/SongVolume.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotPosition place{5, 0};

struct ArmedMixer : MixerRig {
    ArmedMixer()
    {
        app.workspace.showSide(PatternSide::automation);
        app.workspace.putAutomationNote(place);
        app.workspace.setArmed(true);
        REQUIRE(app.workspace.isArmed());
        deliverChanges();
        before = app.editor.song();
    }

    ControlChanges changes() const { return app.workspace.shownAutomation().at(place).changes; }

    /// The settings of the tracks and the Master are the ones from before.
    void checkSettingsStay() const
    {
        CHECK(app.editor.song().tracks == before.tracks);
        CHECK(app.editor.song().masterVolume == before.masterVolume);
    }

    Song before;
};

} // namespace

TEST_CASE("faders, MUTE and SOLO go into an armed note, and the mixer shows what it has")
{
    ArmedMixer rig;
    FaderMouse{rig.fader("Track 3")}.drag(30);
    rig.deliverChanges();
    REQUIRE(rig.changes().size() == 1);
    const auto lower = std::get<double>(rig.changes().at("track.3.volume"));
    CHECK(lower < startVolume);
    CHECK(rig.fader("Track 3").volume().value() == juce::roundToInt(lower));
    CHECK(rig.number("Track 3").getText() == juce::String(juce::roundToInt(lower)) + "%");

    click(*rig.panel, "Track 1 mute");
    click(*rig.panel, "Track 16 solo");
    FaderMouse{rig.fader("Master")}.drag(30);
    rig.deliverChanges();
    CHECK(rig.changes().size() == 4);
    CHECK(rig.changes().at("track.1.mute") == ControlValue{std::string{"on"}});
    CHECK(rig.changes().at("track.16.solo") == ControlValue{std::string{"on"}});
    CHECK(rig.changes().contains("master.volume"));
    CHECK(rig.button(1, "mute").getToggleState());
    rig.checkSettingsStay();

    click(*rig.panel, "Track 1 mute"); // The note keeps this one, too. It opens a track that the song has muted.
    rig.deliverChanges();
    CHECK(rig.changes().at("track.1.mute") == ControlValue{std::string{"off"}});

    rig.app.workspace.setArmed(false);
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("one drag of a fader into a note is one undo step, and Undo leaves the note there")
{
    ArmedMixer rig;
    FaderMouse{rig.fader("Track 3")}.drag(30);
    rig.app.workspace.undo();
    CHECK(rig.changes().empty());
    rig.checkSettingsStay();
}

TEST_CASE("a double click on a fader that is at its usual place already puts that volume into the note")
{
    ArmedMixer rig;
    FaderMouse{rig.fader("Track 3")}.doubleClick();
    CHECK(rig.changes() == ControlChanges{{"track.3.volume", static_cast<double>(startVolume)}});
    rig.checkSettingsStay();
}

TEST_CASE("the small Volume slider beside Record goes into an armed note as the Master does")
{
    ArmedMixer rig;
    SongVolume volume{rig.app};
    volume.setSize(195, look::size::touchTarget);
    auto& slider = find<juce::Slider>(volume, "Volume");
    slider.setValue(slider.getMinimum() + 3, juce::sendNotificationSync);
    rig.deliverChanges();
    CHECK(rig.changes().size() == 1);
    CHECK(rig.changes().contains("master.volume"));
    CHECK(slider.getValue() == doctest::Approx(slider.getMinimum() + 3));
    rig.checkSettingsStay();
}

TEST_CASE("the numbers beside the faders go into an armed note")
{
    ArmedMixer rig;
    rig.number("Track 2").setText("40", juce::sendNotificationSync);
    CHECK(rig.changes() == ControlChanges{{"track.2.volume", 40.0}});
    rig.checkSettingsStay();
}
