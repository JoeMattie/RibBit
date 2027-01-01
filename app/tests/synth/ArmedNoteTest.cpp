#include "../HiddenWindow.h"
#include "SynthRig.h"
#include "synth/instruments/ControlTable.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotPosition place{0, 4};

/// The Synth panel with all controls that the app has, and an armed automation note without changes.
struct ArmedSynth : SynthRig {
    ArmedSynth() : SynthRig(controlTable())
    {
        openPage();
        app.workspace.showSide(PatternSide::automation);
        app.workspace.putAutomationNote(place);
        app.workspace.setArmed(true);
        REQUIRE(app.workspace.isArmed());
        settle();
        before = app.editor.song();
        stepsBefore = undoStepsIn(app.editor);
    }

    ControlChanges changes() const { return app.workspace.shownAutomation().at(place).changes; }

    /// Nothing but this note differs from the song before.
    void checkOnlyTheNoteChanged()
    {
        Song now = app.editor.song();
        for (auto& pattern : now.patterns)
            for (auto& [position, note] : pattern.automation)
                note.changes.clear();
        CHECK(now == before);
    }

    int newUndoSteps() { return undoStepsIn(app.editor) - stepsBefore; }

    Song before;
    int stepsBefore = 0;
};

/// During a drag, a part of the window takes Escape before any control gets it. So typeKey() would do nothing here.
void pressEscape(HiddenWindow& window)
{
    CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
}

} // namespace

TEST_CASE("a control that somebody moves while a note is armed goes into the note, and the sound of the song stays")
{
    ArmedSynth rig;
    Pointer finger{*rig.tile("cutoff")};
    finger.press();
    for (int move = 0; move < 8; ++move)
        finger.moveBy(0, 10);
    finger.release();
    rig.settle();

    CHECK(rig.changes().size() == 1);
    REQUIRE(rig.changes().contains("instrument.1.cutoff"));
    const auto stored = std::get<double>(rig.changes().at("instrument.1.cutoff"));
    CHECK(stored < controlInfo(Control::cutoff).defaultValue);
    CHECK(rig.valueOf("cutoff") == stored); // The slider shows it.
    CHECK(rig.newUndoSteps() == 1);         // For the whole drag.
    rig.checkOnlyTheNoteChanged();

    rig.app.workspace.tapSlot({0, 0});
    rig.settle();
    CHECK(rig.valueOf("cutoff") == controlInfo(Control::cutoff).defaultValue);
}

TEST_CASE("every control of the Synth panel goes into an armed note, and nowhere else")
{
    ArmedSynth rig;
    for (const auto& info : controlTable()) {
        const std::string name = "instrument.1." + std::string{info.id};
        if (!ControlName::from(name))
            continue; // The chord and the roll of an old sound. They are not on the panel.
        CAPTURE(name);
        auto other = info.defaultValue == info.highest ? info.lowest : info.highest;
        if (info.control == Control::waveform)
            --other; // The highest one is a drawn wave, and this sound has none.
        rig.instrument.set(info, other);
        rig.settle();
        CHECK(rig.changes().contains(name));
        CHECK(rig.instrument.value(info) == other);
        CHECK(rig.instrument.isInNote(info));
    }
    CHECK(rig.changes().size() > 20);
    rig.checkOnlyTheNoteChanged();
}

TEST_CASE("choosing a wave while a note is armed goes into the note")
{
    ArmedSynth rig;
    auto& waves = *rig.choices("waveform");
    press(waves, "Wave Saw");
    rig.settle();
    CHECK(rig.changes() == ControlChanges{{"instrument.1.waveform", std::string{"saw"}}});
    CHECK(buttonNamed(waves, "Wave Saw").getToggleState());
    rig.checkOnlyTheNoteChanged();
}

TEST_CASE("a control that was turned away and back again stays in the note, so that the song returns to that value")
{
    ArmedSynth rig;
    Pointer finger{*rig.tile("cutoff")};
    finger.press();
    finger.moveBy(0, 40);
    finger.moveBy(0, -40);
    finger.release();
    CHECK(rig.changes() == ControlChanges{{"instrument.1.cutoff", controlInfo(Control::cutoff).defaultValue}});
    CHECK(rig.newUndoSteps() == 1);
}

TEST_CASE("a control that stands at its end goes into the note when somebody turns it further")
{
    const auto& cutoff = controlInfo(Control::cutoff);
    REQUIRE(cutoff.defaultValue == cutoff.highest);
    ArmedSynth rig;
    auto& tile = *rig.tile("cutoff");
    Pointer finger{tile};
    SUBCASE("a drag")
    {
        finger.press();
        for (int move = 0; move < 4; ++move)
            finger.moveBy(0, -10);
        finger.release();
    }
    SUBCASE("the wheel") { finger.turnWheel(1); }
    SUBCASE("a key") { CHECK(tile.keyPressed(juce::KeyPress{juce::KeyPress::upKey})); }
    rig.settle();
    CHECK(rig.changes() == ControlChanges{{"instrument.1.cutoff", cutoff.highest}});
    CHECK(rig.newUndoSteps() == 1);
    rig.checkOnlyTheNoteChanged();
}

TEST_CASE("a tap on a control puts nothing into the note, and Escape takes a turn at its end out again")
{
    ArmedSynth rig;
    Pointer{*rig.tile("volume")}.tap();
    rig.settle();
    CHECK(rig.changes().empty());

    HiddenWindow window{*rig.page};
    Pointer finger{*rig.tile("cutoff")};
    finger.press();
    finger.moveBy(0, -40);
    CHECK(rig.changes().contains("instrument.1.cutoff"));
    pressEscape(window);
    CHECK(rig.changes().empty());
    finger.release();
    rig.settle();
    CHECK(rig.changes().empty());
}

TEST_CASE("a double click on a control that has its usual value already puts that value into the note")
{
    ArmedSynth rig;
    Pointer{*rig.tile("cutoff")}.doubleTap();
    rig.settle();
    CHECK(rig.changes() == ControlChanges{{"instrument.1.cutoff", controlInfo(Control::cutoff).defaultValue}});
    rig.checkOnlyTheNoteChanged();
}

TEST_CASE("what a note cannot change stays as it is while one is armed, and a message says why")
{
    ArmedSynth rig;
    Ear ear{rig.app.workspace};
    const auto refused = [&](const auto& action) {
        ear.message.clear();
        action();
        rig.settle();
        CHECK(ear.message.contains("Write"));
        CHECK(rig.changes().empty());
        rig.checkOnlyTheNoteChanged();
    };
    refused([&] { rig.instrument.setDrum(true); });
    refused([&] { rig.instrument.loadNext(1); });
    refused([&] { rig.instrument.addCopy(); });
    refused([&] { rig.instrument.set(controlInfo(Control::chord), 2); });
    refused([&] { rig.instrument.set(controlInfo(Control::roll), 1); });
    for (const auto kind : {SoundFolder::Kind::own, SoundFolder::Kind::song})
        CHECK_FALSE(rig.instrument.saveAs("Mine", {kind}).ok());
    CHECK(rig.own.all().empty());
    CHECK(rig.app.editor.song().savedSounds.empty());
}

TEST_CASE("while a note is armed, an instrument cannot get the sound of another one, and a message says why")
{
    ArmedSynth rig;
    const InstrumentNumber another{2};
    REQUIRE(rig.app.workspace.change(addInstrument(builtInPresets().back().sound)));
    REQUIRE(rig.app.workspace.isArmed());
    rig.before = rig.app.editor.song();
    REQUIRE_FALSE(rig.instrument.hasSoundOf(another));
    Ear ear{rig.app.workspace};
    rig.instrument.loadFrom(another);
    rig.settle();
    CHECK(ear.message.contains("Write"));
    CHECK(rig.app.editor.song() == rig.before);
}

TEST_CASE("while the song is stopped, the keys sound as the armed note has it")
{
    ArmedSynth rig;
    Workspace& workspace = rig.app.workspace;
    const auto loudnessOfKey = [&] {
        rig.settle();
        rig.run(48000); // Nothing sounds on from before.
        const auto key = workspace.pressKey(Pitch{60});
        const float loudest = rig.run(9600);
        workspace.letGo(key);
        return loudest;
    };
    rig.instrument.set(controlInfo(Control::volume), controlInfo(Control::volume).lowest);
    CHECK(loudnessOfKey() < 0.001f);
    workspace.setArmed(false);
    CHECK(loudnessOfKey() > 0.01f);
    rig.checkOnlyTheNoteChanged();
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

TEST_CASE("the rest of a drag goes nowhere when its note is not armed any more")
{
    const auto checkDrag = [](void (*endArming)(Workspace&), bool withEscape) {
        ArmedSynth rig;
        HiddenWindow window{*rig.page};
        Pointer finger{*rig.tile("cutoff")};
        finger.press();
        finger.moveBy(0, 40);
        REQUIRE(rig.changes().contains("instrument.1.cutoff"));
        const int before = rig.app.workspace.armings();
        endArming(rig.app.workspace);
        REQUIRE(rig.app.workspace.armings() != before);
        const Song now = rig.app.editor.song();
        const int steps = undoStepsIn(rig.app.editor);

        finger.moveBy(0, 40); // Before the page has heard of it.
        rig.settle();
        finger.moveBy(0, -20);
        if (withEscape)
            pressEscape(window);
        finger.releaseAfter(0, 40);
        rig.settle();
        CHECK(rig.app.editor.song() == now);
        CHECK(undoStepsIn(rig.app.editor) == steps);
    };
    for (const auto& [what, endArming] : endings) {
        for (const bool withEscape : {false, true}) {
            CAPTURE(what);
            CAPTURE(withEscape);
            checkDrag(endArming, withEscape);
        }
    }
}

TEST_CASE("a drag that began before its note was armed does not go on into the note")
{
    ArmedSynth rig;
    rig.app.workspace.setArmed(false);
    rig.settle();
    Pointer finger{*rig.tile("cutoff")};
    finger.press();
    finger.moveBy(0, 40);
    const Song now = rig.app.editor.song();
    CHECK(now.instruments != rig.before.instruments);
    rig.app.workspace.setArmed(true);
    REQUIRE(rig.app.workspace.isArmed());
    finger.moveBy(0, 40);
    finger.release();
    rig.settle();
    CHECK(rig.app.editor.song() == now);
}

TEST_CASE("Arm on an empty Mixer target protects the saved instrument")
{
    ArmedSynth rig;
    rig.app.workspace.selectWriteTrack(10);
    rig.settle();
    REQUIRE(rig.app.workspace.isArmed());
    REQUIRE_FALSE(rig.app.workspace.noteOnControls());
    Pointer finger{*rig.tile("cutoff")};
    finger.press();
    finger.moveBy(0, 40);
    finger.release();
    rig.settle();
    const auto notes = rig.app.workspace.shownAutomation();
    REQUIRE(notes.contains({10, 4}));
    CHECK(notes.at({10, 4}).changes.contains("instrument.1.cutoff"));
    CHECK(rig.newUndoSteps() == 1);
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == rig.before);
}
