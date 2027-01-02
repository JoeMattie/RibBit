#include "SynthRig.h"
#include "core/edit/InstrumentCommands.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
const ControlValues first{{"glide_time", 2.0}, {"tune", 5.0}, {"waveform", "saw"}};

// They have to outlive the rig.
const std::vector<Preset> sounds{{"Test", {.name = "Test", .controls = first}}};

struct ChoiceRig : SynthRig {
    ChoiceRig() : SynthRig{controlTable(), sounds} { openPage(); }

    OscillatorChoice& choice() { return test::find<OscillatorChoice>(*page, "Oscillator"); }
    juce::Button& number(int oscillator)
    {
        return *dynamic_cast<juce::Button*>(choice().getChildComponent(oscillator - 1));
    }
    juce::Button& onOff() { return *dynamic_cast<juce::Button*>(choice().getChildComponent(4)); }
    juce::Button& solo() { return *dynamic_cast<juce::Button*>(choice().getChildComponent(5)); }
    juce::Button& copyFrom() { return test::buttonNamed(choice(), "Copy from..."); }

    void open(int oscillator)
    {
        number(oscillator).onClick();
        settle();
    }
    void switchIt()
    {
        REQUIRE(onOff().isEnabled());
        onOff().onClick();
        settle();
    }
    void pressSolo()
    {
        REQUIRE(solo().isEnabled());
        solo().onClick();
        settle();
    }
    void set(Control control, double value)
    {
        instrument.set(controlInfo(control), value);
        settle();
    }
    const ControlValues& settings(int oscillator) const { return settingsOf(sound(), static_cast<size_t>(oscillator - 1)); }
};

ControlValues with(ControlValues settings, const std::string& id, const ControlValue& value)
{
    settings[id] = value;
    return settings;
}

const ControlValues copyOfFirst{{"oscillator", "on"}, {"tune", 5.0}, {"waveform", "saw"}};

constexpr SlotPosition armedSlot{0, 4};

// With oscillator 2 on and open, and then an armed automation note without changes.
struct ArmedChoiceRig : ChoiceRig {
    ArmedChoiceRig()
    {
        open(2);
        switchIt();
        app.workspace.showSide(PatternSide::automation);
        app.workspace.putAutomationNote(armedSlot);
        app.workspace.setArmed(true);
        REQUIRE(app.workspace.isArmed());
        settle();
    }

    ControlChanges changes() const { return app.workspace.shownAutomation().at(armedSlot).changes; }
};

constexpr Note c2{.pitch = Pitch{60}};

// With oscillator 2 on, open and turned down, so that only the first one can be heard.
struct SoloRig : ChoiceRig {
    SoloRig()
    {
        open(2);
        switchIt();
        set(Control::volume, 0);
    }

    bool isHeard()
    {
        run(2000); // More than the 20 ms of a change.
        return run(4000) > 0.01f;
    }
};
} // namespace

TEST_CASE("a sound starts with its first oscillator open, which is always on")
{
    ChoiceRig rig;
    CHECK(rig.number(1).getToggleState());
    CHECK(rig.number(1).getTitle() == "Oscillator 1, Saw");
    for (int other = 2; other <= 4; ++other) {
        CHECK_FALSE(rig.number(other).getToggleState());
        CHECK(rig.number(other).getTitle() == "Oscillator " + juce::String(other) + ", off");
    }
    CHECK(rig.onOff().getButtonText() == "1 is on");
    CHECK_FALSE(rig.onOff().isEnabled());
    CHECK_FALSE(rig.copyFrom().isEnabled());
}

TEST_CASE("an oscillator that is off shows what it would start with, and nothing can change it")
{
    ChoiceRig rig;
    const auto steps = test::undoStepsIn(rig.app.editor);
    rig.open(3);
    CHECK(rig.number(3).getToggleState());
    CHECK(rig.onOff().getButtonText() == "3 is off");
    CHECK(rig.valueOf("tune") == 5);
    CHECK_FALSE(rig.tile("tune")->isEnabled());
    CHECK_FALSE(rig.choices("waveform")->isEnabled());
    CHECK(rig.tile("sound_volume")->isEnabled());
    CHECK(rig.tile("glide_time")->isEnabled());

    Pointer{*rig.tile("tune")}.turnWheel(2);
    CHECK(rig.choices("waveform")->keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
    CHECK(rig.sound().controls == first);
    CHECK_FALSE(hasOtherOscillators(rig.sound()));
    CHECK(test::undoStepsIn(rig.app.editor) == steps);
}

TEST_CASE("an oscillator that is switched on is a copy of the first, and later it comes back as it was")
{
    ChoiceRig rig;
    rig.open(2);
    rig.switchIt();
    CHECK(rig.settings(2) == copyOfFirst);
    CHECK(rig.settings(1) == first);
    CHECK(rig.onOff().getButtonText() == "2 is on");
    CHECK(rig.number(2).getTitle() == "Oscillator 2, Saw");
    REQUIRE(rig.tile("tune")->isEnabled());

    rig.set(Control::tune, -7);
    rig.switchIt();
    CHECK(rig.settings(2) == with(with(copyOfFirst, "tune", -7.0), "oscillator", "off"));
    CHECK(rig.valueOf("tune") == -7);
    CHECK_FALSE(rig.tile("tune")->isEnabled());
    rig.switchIt();
    CHECK(rig.settings(2) == with(copyOfFirst, "tune", -7.0));

    rig.app.editor.undo();
    rig.app.editor.undo();
    rig.app.editor.undo();
    rig.app.editor.undo();
    rig.settle();
    CHECK_FALSE(hasOtherOscillators(rig.sound()));
    CHECK(rig.onOff().getButtonText() == "2 is off");
}

TEST_CASE("the controls change the open oscillator only, but for those of the whole sound")
{
    ChoiceRig rig;
    rig.open(4);
    rig.switchIt();
    rig.set(Control::cutoff, 500);
    CHECK(rig.settings(4) == with(copyOfFirst, "cutoff", 500.0));
    CHECK(rig.settings(1) == first);
    rig.set(Control::soundVolume, 0.5);
    rig.set(Control::glideTime, 4);
    CHECK(rig.settings(4) == with(copyOfFirst, "cutoff", 500.0));
    CHECK(rig.settings(1) == with(with(first, "sound_volume", 0.5), "glide_time", 4.0));

    rig.open(1);
    CHECK(rig.valueOf("cutoff") != 500);
    rig.set(Control::tune, 1);
    CHECK(rig.settings(4) == with(copyOfFirst, "cutoff", 500.0));
}

TEST_CASE("a drag ends when another oscillator is opened, and a typed number still counts for the old one")
{
    ChoiceRig rig;
    rig.open(2);
    rig.switchIt();
    auto& tile = *rig.tile("tune");
    SUBCASE("drag")
    {
        Pointer pointer{tile};
        pointer.press();
        pointer.moveBy(0, -60);
        const auto dragged = rig.settings(2);
        CHECK(dragged != copyOfFirst);
        rig.open(1);
        pointer.moveBy(0, -60);
        pointer.release();
        CHECK(rig.settings(2) == dragged);
    }
    SUBCASE("typing")
    {
        tile.startTyping("9");
        rig.open(1);
        CHECK(rig.settings(2) == with(copyOfFirst, "tune", 9.0));
    }
    CHECK(rig.settings(1) == first);
}

TEST_CASE("an oscillator takes over all settings of another one that is on")
{
    ChoiceRig rig;
    rig.open(2);
    rig.switchIt();
    CHECK(rig.copyFrom().isEnabled());
    rig.set(Control::tune, 12);
    rig.set(Control::pan, -50);
    const auto second = rig.settings(2);

    SUBCASE("into the first, which keeps those of the whole sound")
    {
        rig.open(1);
        CHECK(rig.copyFrom().isEnabled());
        rig.instrument.copyFromOscillator(1);
        auto expected = with(second, "glide_time", 2.0);
        expected.erase("oscillator");
        CHECK(rig.settings(1) == expected);
        CHECK(rig.settings(2) == second);
    }
    SUBCASE("into another one")
    {
        rig.open(3);
        CHECK_FALSE(rig.copyFrom().isEnabled());
        rig.instrument.copyFromOscillator(1);
        CHECK(rig.settings(3).empty());
        rig.switchIt();
        rig.set(Control::resonance, 40);
        rig.instrument.copyFromOscillator(1);
        CHECK(rig.settings(3) == second);
        rig.app.editor.undo();
        CHECK(rig.settings(3) == with(copyOfFirst, "resonance", 40.0));
    }
    SUBCASE("but not from one that is off")
    {
        rig.switchIt();
        rig.open(1);
        CHECK_FALSE(rig.copyFrom().isEnabled());
    }
}

TEST_CASE("Undo and Redo open the oscillator that they change")
{
    ChoiceRig rig;
    rig.open(2);
    rig.switchIt();
    rig.set(Control::tune, 12);
    rig.open(1);
    rig.set(Control::cutoff, 500);
    rig.open(3);
    const auto undo = [&rig] {
        rig.app.editor.undo();
        rig.settle();
    };
    undo();
    CHECK(rig.number(1).getToggleState());
    CHECK(rig.settings(1) == first);
    undo();
    CHECK(rig.number(2).getToggleState());
    CHECK(rig.valueOf("tune") == 5);
    rig.app.editor.redo();
    rig.settle();
    CHECK(rig.number(2).getToggleState());
    CHECK(rig.valueOf("tune") == 12);
    rig.app.editor.redo();
    rig.settle();
    CHECK(rig.number(1).getToggleState());
    CHECK(rig.valueOf("cutoff") == 500);
}

TEST_CASE("the open oscillator stays open when Undo changes something of the whole sound, and when a number is typed")
{
    ChoiceRig rig;
    rig.open(2);
    rig.switchIt();
    rig.set(Control::soundVolume, 0.5);
    rig.app.editor.undo();
    rig.settle();
    CHECK(rig.number(2).getToggleState());

    rig.tile("tune")->startTyping("9");
    rig.open(1);
    CHECK(rig.settings(2) == with(copyOfFirst, "tune", 9.0));
    CHECK(rig.number(1).getToggleState());
}

TEST_CASE("an oscillator takes over the drawn wave of the other one, or that there is none")
{
    const ControlValue hill = DrawnWave{"Hill", {-10'000, 10'000, -10'000}};
    const ControlValue steps = DrawnWave{"Steps", {-10'000, -10'000, 10'000, 10'000}};
    const ControlValue damaged = UnknownValue{R"({"name":"A","points":[0]})"};
    const auto without = [](double tune) {
        return ControlValues{{"oscillator", "on"}, {"tune", tune}, {"waveform", "square"}};
    };
    const auto withWave = [](const ControlValue& wave) {
        return ControlValues{{"oscillator", "on"}, {"waveform", "drawn"}, {"drawn_wave", wave}};
    };
    for (const auto& from : {withWave(hill), without(1)})
        for (const auto& into : {withWave(steps), withWave(damaged), without(2)}) {
            ChoiceRig rig;
            const auto here = rig.instrument.number();
            REQUIRE(rig.app.workspace.change(setOscillator(here, 1, from)));
            REQUIRE(rig.app.workspace.change(setOscillator(here, 2, into)));
            rig.settle();
            rig.open(3);
            rig.instrument.copyFromOscillator(1);
            CHECK(rig.settings(3) == from);
            CHECK(rig.settings(2) == from);
            rig.app.workspace.undo();
            CHECK(rig.settings(3) == into);
        }
}

TEST_CASE("returning to an instrument opens the first oscillator even after a short visit to another instrument")
{
    ChoiceRig rig;
    rig.open(2);
    rig.instrument.addCopy();
    rig.settle();
    REQUIRE(rig.number(1).getToggleState());
    rig.instrument.open(1);
    rig.settle();
    CHECK(rig.number(1).getToggleState());
}

TEST_CASE("another sound opens with its first oscillator")
{
    ChoiceRig rig;
    rig.open(2);
    rig.switchIt();
    rig.instrument.addCopy();
    rig.settle();
    CHECK(rig.number(1).getToggleState());
    CHECK(rig.number(2).getTitle() == "Oscillator 2, Saw");
}

TEST_CASE("each oscillator goes back to its own value in the preset")
{
    ChoiceRig rig;
    rig.open(2);
    rig.switchIt();
    rig.set(Control::tune, 12);
    REQUIRE(rig.instrument.saveAs("Two").ok());
    rig.set(Control::tune, 3);
    CHECK(rig.instrument.presetValue(controlInfo(Control::tune)) == 12);
    CHECK(rig.instrument.differsFromPreset());
    rig.tile("tune")->backToPreset();
    CHECK(rig.valueOf("tune") == 12);
    CHECK_FALSE(rig.instrument.differsFromPreset());
    rig.open(1);
    CHECK(rig.instrument.presetValue(controlInfo(Control::tune)) == 5);
}

TEST_CASE("arming an automation note leaves the open oscillator open, and so does the end of the arming")
{
    ArmedChoiceRig rig;
    CHECK(rig.number(2).getToggleState());
    CHECK(rig.instrument.oscillator() == 1);
    rig.app.workspace.setArmed(false);
    CHECK(rig.instrument.oscillator() == 1); // Before the page has heard of it as well.
    rig.settle();
    CHECK(rig.number(2).getToggleState());
}

TEST_CASE("while a note is armed, the controls of an oscillator go into it under a name of their own")
{
    ArmedChoiceRig rig;
    const Song before = rig.app.editor.song();
    rig.set(Control::cutoff, 500);
    test::press(*rig.choices("waveform"), "Wave Pulse");
    rig.set(Control::soundVolume, 0.5);
    CHECK(rig.changes() == ControlChanges{{"instrument.1.oscillator.2.cutoff", 500.0},
                                          {"instrument.1.oscillator.2.waveform", "pulse"},
                                          {"instrument.1.sound_volume", 0.5}});
    CHECK(rig.app.editor.song().instruments == before.instruments);
    CHECK(rig.valueOf("cutoff") == 500);
    CHECK(rig.instrument.isInNote(controlInfo(Control::cutoff)));
    CHECK(rig.instrument.valueIn(1, controlInfo(Control::cutoff)) == 500);
    CHECK(rig.instrument.oscillatorAlone().controls.at("cutoff") == ControlValue{500.0});
    CHECK(rig.number(2).getTitle() == "Oscillator 2, Pulse, changed by the note");

    rig.open(1);
    CHECK(rig.valueOf("cutoff") == controlInfo(Control::cutoff).defaultValue);
    CHECK_FALSE(rig.instrument.isInNote(controlInfo(Control::cutoff)));
    CHECK(rig.instrument.isInNote(controlInfo(Control::soundVolume)));

    // Undo opens the one that it changes in the note. The first was that of the whole sound.
    rig.app.editor.undo();
    rig.settle();
    CHECK(rig.number(1).getToggleState());
    rig.app.editor.undo();
    rig.settle();
    CHECK(rig.number(2).getToggleState());
    CHECK(rig.changes() == ControlChanges{{"instrument.1.oscillator.2.cutoff", 500.0}});
}

TEST_CASE("an armed note cannot switch an oscillator or copy one, and a message says why")
{
    ArmedChoiceRig rig;
    test::Ear ear{rig.app.workspace};
    const Song before = rig.app.editor.song();
    SUBCASE("off") { rig.instrument.switchOscillator(1, false); }
    SUBCASE("on") { rig.instrument.switchOscillator(2, true); }
    SUBCASE("copy") { rig.instrument.copyFromOscillator(0); }
    CHECK(ear.message.contains("Write"));
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("Solo lets only the open oscillator be heard, and goes along to another one")
{
    SoloRig rig;
    rig.app.engine.keyDown(0, c2);
    CHECK(rig.isHeard());
    CHECK(rig.solo().getTitle() == "Oscillator 2 solo");
    CHECK_FALSE(rig.solo().getToggleState());

    rig.pressSolo();
    CHECK(rig.solo().getToggleState());
    CHECK_FALSE(rig.isHeard());
    rig.open(1);
    CHECK(rig.solo().getTitle() == "Oscillator 1 solo");
    CHECK(rig.solo().getToggleState());
    CHECK(rig.isHeard());
    rig.open(3); // It is off.
    CHECK_FALSE(rig.isHeard());

    rig.pressSolo();
    CHECK_FALSE(rig.solo().getToggleState());
    CHECK(rig.isHeard());
}

TEST_CASE("Solo counts in the song and with Hold to hear, too")
{
    SoloRig rig;
    rig.put(0, 0, c2);
    rig.pressSolo();
    for (const int oscillator : {2, 1}) {
        CAPTURE(oscillator);
        rig.open(oscillator);
        Pointer hold{rig.inTitle("Hold to hear")};
        hold.press();
        CHECK(rig.isHeard() == (oscillator == 1));
        hold.release();
        CHECK_FALSE(rig.isStillSounding());

        rig.app.workspace.togglePlay();
        CHECK(rig.isHeard() == (oscillator == 1));
        rig.app.workspace.togglePlay();
        CHECK_FALSE(rig.isStillSounding());
    }
}

TEST_CASE("Solo leaves the song as it is, so there is nothing to undo or to save, and a saved file is the same")
{
    SoloRig rig;
    const auto rules = soundRulesOf(controlTable());
    const auto textOfSong = [&] { return songToText(rig.app.editor.song(), rules).value(); };
    const auto before = textOfSong();
    const auto steps = test::undoStepsIn(rig.app.editor);
    rig.app.editor.markSaved();
    rig.settle();

    rig.pressSolo();
    rig.open(1);
    CHECK(rig.instrument.isSolo());
    CHECK_FALSE(rig.app.editor.hasUnsavedChanges());
    CHECK(textOfSong() == before);
    CHECK(test::undoStepsIn(rig.app.editor) == steps);
}

TEST_CASE("Solo does not go into an armed note, and each stays on without the other")
{
    ArmedChoiceRig rig;
    rig.pressSolo();
    CHECK(rig.instrument.isSolo());
    CHECK(rig.app.workspace.isArmed());
    CHECK(rig.changes() == ControlChanges{});
    rig.app.workspace.setArmed(false);
    rig.settle();
    CHECK(rig.instrument.isSolo());
}

TEST_CASE("Solo goes off when another instrument, sound or song opens, and when the panel closes")
{
    SoloRig rig;
    rig.pressSolo();
    rig.app.engine.keyDown(0, c2);
    REQUIRE_FALSE(rig.isHeard());
    SUBCASE("another instrument, and back")
    {
        rig.instrument.addCopy();
        rig.settle();
        REQUIRE(rig.instrument.number() == InstrumentNumber{2});
        rig.instrument.open(1);
    }
    SUBCASE("the empty slot, and back")
    {
        rig.instrument.open(2);
        rig.settle();
        REQUIRE(rig.instrument.isEmptySlot());
        rig.instrument.open(1);
    }
    SUBCASE("another sound")
    {
        rig.instrument.load({.name = "Other", .controls = {{"waveform", "sine"}}});
    }
    SUBCASE("another song")
    {
        REQUIRE(rig.app.workspace.openSong(makeNewSong()).ok());
    }
    SUBCASE("the panel closes")
    {
        rig.closePage();
    }
    rig.settle();
    CHECK_FALSE(rig.instrument.isSolo());
    if (rig.page != nullptr)
        CHECK_FALSE(rig.solo().getToggleState());
    rig.app.engine.keyDown(0, c2);
    CHECK(rig.isHeard());
}

TEST_CASE("Solo goes off when the list of sounds hides its button, and stays off after that")
{
    SoloRig rig;
    rig.pressSolo();
    rig.app.engine.keyDown(0, c2);
    REQUIRE_FALSE(rig.isHeard());
    juce::String way, back;
    SUBCASE("the list of sounds")
    {
        way = "Sound: " + rig.shownSoundName();
        back = "Edit";
    }
    SUBCASE("Save as")
    {
        way = "Save as";
        back = "Cancel";
    }
    const auto& controls = *rig.choice().findParentComponentOfClass<ControlsView>();
    test::press(rig.page->titleRow(), way);
    rig.settle();
    REQUIRE_FALSE(controls.isVisible());
    CHECK_FALSE(rig.instrument.isSolo());
    CHECK(rig.isHeard());

    test::press(back == "Edit" ? *rig.page : rig.page->titleRow(), back);
    rig.settle();
    REQUIRE(controls.isVisible());
    CHECK_FALSE(rig.solo().getToggleState());
    CHECK(rig.isHeard());
}

TEST_CASE("Solo stands between the switch and Copy from..., and a finger can hit each of them")
{
    ChoiceRig rig;
    CHECK(rig.solo().getY() > rig.onOff().getBottom());
    CHECK(rig.copyFrom().getY() > rig.solo().getBottom());
    for (const auto* button : {&rig.onOff(), &rig.solo(), &rig.copyFrom()}) {
        CHECK(button->getHeight() >= look::size::touchTarget);
        CHECK(button->getHeight() == rig.solo().getHeight());
    }
}

TEST_CASE("the oscillator switch tells a screen reader whether the open oscillator is on")
{
    ChoiceRig rig;
    rig.open(2);
    const auto reader = static_cast<juce::Component&>(rig.onOff()).createAccessibilityHandler();
    REQUIRE(reader != nullptr);
    CHECK(reader->getTitle() == "Oscillator 2");
    CHECK(reader->getCurrentState().isCheckable());
    CHECK_FALSE(reader->getCurrentState().isChecked());
    rig.switchIt();
    CHECK(reader->getCurrentState().isChecked());
}

TEST_CASE("Write refuses an accessibility toggle without changing the oscillator lamp or checked state")
{
    ArmedChoiceRig rig;
    auto& button = rig.onOff();
    const auto reader = static_cast<juce::Component&>(button).createAccessibilityHandler();
    REQUIRE(reader != nullptr);
    REQUIRE(rig.instrument.isOscillatorOn(1));
    const auto before = rig.app.editor.song();
    const auto lamp = [&] {
        const auto image = button.createComponentSnapshot(button.getLocalBounds());
        return image.getPixelAt(image.getWidth() / 2, juce::roundToInt(image.getHeight() * 0.68));
    };
    const auto lit = lamp();
    REQUIRE(reader->getActions().invoke(juce::AccessibilityActionType::toggle));
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.instrument.isOscillatorOn(1));
    CHECK(button.getToggleState());
    CHECK(reader->getCurrentState().isChecked());
    CHECK(lamp() == lit);
}
