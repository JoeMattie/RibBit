#include "FaderMouse.h"
#include "MixerRig.h"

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

    click(rig.board(), "Track 1 mute");
    click(rig.board(), "Track 16 solo");
    FaderMouse{rig.fader("Master")}.drag(30);
    rig.deliverChanges();
    CHECK(rig.changes().size() == 4);
    CHECK(rig.changes().at("track.1.mute") == ControlValue{std::string{"on"}});
    CHECK(rig.changes().at("track.16.solo") == ControlValue{std::string{"on"}});
    CHECK(rig.changes().contains("master.volume"));
    CHECK(rig.button(1, "mute").getToggleState());
    rig.checkSettingsStay();

    click(rig.board(), "Track 1 mute"); // The note keeps this one, too. It opens a track that the song has muted.
    rig.deliverChanges();
    CHECK(rig.changes().at("track.1.mute") == ControlValue{std::string{"off"}});

    rig.app.workspace.tapSlot({0, 0});
    rig.checkThatThePanelShowsTheSong();
}

TEST_CASE("what a track sends goes into an armed note, and one drag of it is one undo step")
{
    ArmedMixer rig;
    auto& box = rig.send(3, 1);
    FaderMouse{box}.drag(-105.0f);
    rig.deliverChanges();
    CHECK(rig.changes() == ControlChanges{{"track.3.send_1", 50.0}});
    CHECK(box.amount() == 50);
    CHECK(box.isInNote());
    CHECK_FALSE(rig.send(4, 1).isInNote());
    rig.checkSettingsStay();

    rig.app.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.changes().empty());
    CHECK(box.amount() == 0);
    CHECK_FALSE(box.isInNote());
}

TEST_CASE("a send that stands at its end goes into the note when somebody moves it further")
{
    ArmedMixer rig;
    auto& box = rig.send(3, 1);
    FaderMouse mouse{box};
    mouse.press(80);
    mouse.release();
    CHECK(rig.changes().empty()); // Nobody has moved it.
    SUBCASE("a drag")
    {
        mouse.drag(30);
    }
    SUBCASE("the wheel")
    {
        mouse.turnWheel(-1);
    }
    SUBCASE("a key")
    {
        CHECK(box.keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
    }
    SUBCASE("a double click")
    {
        mouse.doubleClick();
    }
    CHECK(rig.changes() == ControlChanges{{"track.3.send_1", 0.0}});
    rig.checkSettingsStay();
}

TEST_CASE("a send to an empty place never goes into an armed note")
{
    ArmedMixer rig;
    REQUIRE_FALSE(rig.send(3, 2).isEnabled());
    FaderMouse mouse{rig.send(3, 2)};
    mouse.drag(-105.0f);
    mouse.drag(30);
    mouse.turnWheel(-1);
    mouse.doubleClick();
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("the rest of a drag of a send goes nowhere when its note is not armed any more")
{
    ArmedMixer rig;
    FaderMouse mouse{rig.send(3, 1)};
    mouse.press(80);
    mouse.moveTo(60);
    REQUIRE(rig.changes().contains("track.3.send_1"));
    rig.app.workspace.setArmed(false);
    rig.app.workspace.stepForward();
    const Song now = rig.app.editor.song();
    mouse.moveTo(40); // Before the mixer has heard of it.
    rig.deliverChanges();
    mouse.moveTo(20);
    mouse.releaseAt(10);
    CHECK(rig.app.editor.song() == now);
}

TEST_CASE("effects stay as they are while a note is armed, and RibBit says why")
{
    ArmedMixer rig;
    Ear ear{rig.app.workspace};
    const auto checkRefusal = [&](const char* what, const std::function<void()>& change) {
        CAPTURE(what);
        ear.message.clear();
        change();
        rig.deliverChanges();
        CHECK(ear.message.contains("Armed"));
        CHECK(rig.app.editor.song() == rig.before);
        CHECK(rig.changes().empty());
        CHECK(rig.app.workspace.isArmed());
        CHECK(rig.setting(1, "Left").amount() == Delay{}.left.value());
        CHECK(rig.isShown(rig.setting(1, "Left")));
        CHECK_FALSE(rig.isShown(rig.setting(2, "Left")));
    };
    checkRefusal("a setting", [&] { FaderMouse{rig.setting(1, "Left")}.drag(-105.0f); });
    checkRefusal("Remove", [&] { click(*rig.panel, "Remove FX 1"); });
    checkRefusal("another effect", [&] { rig.add("Delay", 2); });

    rig.app.workspace.setArmed(false);
    rig.deliverChanges();
    FaderMouse{rig.setting(1, "Repeats")}.turnWheel(1);
    CHECK(rig.app.editor.song().effects[0] == Effect{Delay{.repeats = Repeats{Delay{}.repeats.value() + 1}}});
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
    REQUIRE(rig.track(2) == startVolume);
    FaderMouse{rig.fader("Track 3")}.doubleClick();
    CHECK(rig.changes() == ControlChanges{{"track.3.volume", static_cast<double>(startVolume)}});
    rig.checkSettingsStay();
}

TEST_CASE("a fader that stands at its end goes into the note when somebody moves it further")
{
    ArmedMixer rig;
    auto& fader = rig.fader("Master");
    REQUIRE(fader.volume().value() == Volume::highest);
    FaderMouse mouse{fader};
    mouse.press(80);
    mouse.release();
    CHECK(rig.changes().empty()); // Nobody has moved it.
    SUBCASE("a drag")
    {
        mouse.drag(-30);
    }
    SUBCASE("the wheel")
    {
        mouse.turnWheel(1);
    }
    SUBCASE("a key")
    {
        CHECK(fader.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    }
    CHECK(rig.changes() == ControlChanges{{"master.volume", static_cast<double>(Volume::highest)}});
    rig.checkSettingsStay();
    rig.app.workspace.undo();
    CHECK(rig.changes().empty());
}

TEST_CASE("the wheel writes a volume into an armed note in steps of one percent, and one run of it is one step to undo")
{
    ArmedMixer rig;
    REQUIRE(rig.track(2) == startVolume);
    FaderMouse mouse{rig.fader("Track 3")};
    for (int notch = 1; notch <= 3; ++notch) {
        mouse.turnWheel(1);
        CHECK(rig.changes() == ControlChanges{{"track.3.volume", static_cast<double>(startVolume + notch)}});
    }
    rig.checkSettingsStay();
    rig.app.workspace.undo();
    CHECK(rig.changes().empty());
}

TEST_CASE("the numbers beside the faders go into an armed note")
{
    ArmedMixer rig;
    rig.number("Track 2").setText("40", juce::sendNotificationSync);
    CHECK(rig.changes() == ControlChanges{{"track.2.volume", 40.0}});
    rig.checkSettingsStay();
}

namespace {
/// What ends the arming while a hand still holds a control.
const std::vector<std::pair<const char*, void (*)(Workspace&)>> endings{
    {"the button Arm, with a second finger", [](Workspace& w) { w.setArmed(false); }},
    {"a step", [](Workspace& w) { w.stepForward(); }},
    {"the other side", [](Workspace& w) { w.showSide(PatternSide::notes); }},
    {"Undo until the note is gone",
     [](Workspace& w) {
         for (int step = 0; step < 3 && w.isArmed(); ++step)
             w.undo();
     }},
};
} // namespace

TEST_CASE("the rest of a drag of a fader goes nowhere when its note is not armed any more")
{
    for (const auto& [what, endArming] : endings) {
        CAPTURE(what);
        ArmedMixer rig;
        FaderMouse mouse{rig.fader("Track 3")};
        mouse.press(80);
        mouse.moveTo(100);
        REQUIRE(rig.changes().contains("track.3.volume"));
        endArming(rig.app.workspace);
        REQUIRE_FALSE(rig.app.workspace.isArmed());
        const Song now = rig.app.editor.song();
        mouse.moveTo(110); // Before the mixer has heard of it.
        rig.deliverChanges();
        mouse.moveTo(90);
        mouse.releaseAt(120);
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == now);
    }
}

// The mixer cannot tell by the amount here, because the song and the note have the same one.
TEST_CASE("the rest of a drag goes nowhere, also when the fader stands where the song has it")
{
    for (const auto& [what, endArming] : endings) {
        CAPTURE(what);
        ArmedMixer rig;
        FaderMouse mouse{rig.fader("Track 3")};
        mouse.press(80);
        mouse.moveTo(100);
        mouse.moveTo(85); // Where it began, because the first 5 units do not move a fader.
        REQUIRE(rig.changes().at("track.3.volume") == ControlValue{static_cast<double>(startVolume)});
        endArming(rig.app.workspace);
        REQUIRE_FALSE(rig.app.workspace.isArmed());
        const Song now = rig.app.editor.song();
        mouse.moveTo(110);
        mouse.releaseAt(120);
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == now);
    }
}

TEST_CASE("a drag that began before its note was armed does not go on into the note")
{
    ArmedMixer rig;
    rig.app.workspace.setArmed(false);
    rig.deliverChanges();
    FaderMouse mouse{rig.fader("Track 3")};
    mouse.press(80);
    mouse.moveTo(100);
    const Song now = rig.app.editor.song();
    REQUIRE(now.tracks != rig.before.tracks);
    rig.app.workspace.setArmed(true);
    REQUIRE(rig.app.workspace.isArmed());
    mouse.moveTo(110); // Before the mixer has heard of it.
    rig.deliverChanges();
    mouse.moveTo(90);
    mouse.releaseAt(120);
    rig.deliverChanges();
    CHECK(rig.app.editor.song() == now);
}
