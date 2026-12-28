#include "SynthRig.h"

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
    Pointer{*rig.choices("waveform")}.turnWheel(2);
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
