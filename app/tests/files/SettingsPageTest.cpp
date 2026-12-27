// The page for what somebody sets once, with its sections.

#include "QuickPage.h"
#include "options/SettingsPage.h"
#include "sound/MidiSettings.h"
#include "sound/SoundSettings.h"

using namespace iconsequence;
using test::partOf;

namespace {
struct SettingsRig : test::QuickPage {
    SettingsRig()
    {
        for (const auto* text : {"Options", "Settings"}) {
            button(text).onClick();
            settle();
        }
        REQUIRE(panel() == "Settings");
    }

    // It changes the light of the button first and only then presses it.
    void pressAsScreenReader(const juce::String& text)
    {
        juce::Component& pressed = button(text);
        REQUIRE(pressed.createAccessibilityHandler()->getActions().invoke(juce::AccessibilityActionType::toggle));
        settle();
    }

    bool showsSound() { return partOf<SoundSettings>(page) != nullptr; }
    bool showsMidi() { return partOf<MidiSettings>(page) != nullptr; }
};
} // namespace

TEST_CASE("the settings begin with the sound, and each button in the title row shows its own section")
{
    SettingsRig rig;
    CHECK(rig.showsSound());
    CHECK_FALSE(rig.showsMidi());
    CHECK(rig.button("Sound").getToggleState());

    rig.click(rig.placeOf(rig.button("MIDI")));
    CHECK(rig.showsMidi());
    CHECK_FALSE(rig.showsSound());
    CHECK(rig.button("MIDI").getToggleState());
    CHECK_FALSE(rig.button("Sound").getToggleState());

    rig.click(rig.placeOf(rig.button("Sound")));
    CHECK(rig.showsSound());
    CHECK_FALSE(rig.showsMidi());
}

TEST_CASE("a screen reader switches between the sections, and only the button of the open one is lit")
{
    SettingsRig rig;
    for (const bool shouldBeMidi : {true, false, false, true, true}) {
        CAPTURE(shouldBeMidi);
        rig.pressAsScreenReader(shouldBeMidi ? "MIDI" : "Sound");
        CHECK(rig.showsMidi() == shouldBeMidi);
        CHECK(rig.showsSound() != shouldBeMidi);
        CHECK(rig.button("MIDI").getToggleState() == shouldBeMidi);
        CHECK(rig.button("Sound").getToggleState() != shouldBeMidi);
    }
    rig.click(rig.placeOf(rig.button("Sound")));
    CHECK(rig.showsSound());
}

TEST_CASE("a click on the section that is open leaves it alone")
{
    SettingsRig rig;
    const juce::Component::SafePointer<SoundSettings> before = partOf<SoundSettings>(rig.page);
    rig.click(rig.placeOf(rig.button("Sound")));
    CHECK(before != nullptr);
    CHECK(rig.button("Sound").getToggleState());
}

TEST_CASE("a section that opens while the keyboard is in the one before leaves the keyboard in the panel")
{
    SettingsRig rig;
    auto* menu = partOf<juce::ComboBox>(*partOf<SoundSettings>(rig.page));
    REQUIRE(menu != nullptr);
    menu->grabKeyboardFocus();
    rig.settle();
    rig.pressAsScreenReader("MIDI"); // That does not move the keyboard.
    REQUIRE(rig.showsMidi());
    rig.type(juce::KeyPress{juce::KeyPress::tabKey});
    CHECK(partOf<LargePanel>(rig.page)->hasKeyboardFocus(true));
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK(rig.panel().isEmpty());
}

TEST_CASE("the buttons for the sections are large enough to tap, and in reach beside Close")
{
    SettingsRig rig;
    auto& sound = rig.button("Sound");
    auto& midi = rig.button("MIDI");
    for (auto* button : {&sound, &midi}) {
        CHECK(button->getHeight() == look::size::touchTarget);
        CHECK(button->getWidth() >= look::size::touchTarget);
        CHECK(rig.page.getComponentAt(rig.placeOf(*button)) == button);
        CHECK(button->getTooltip().isNotEmpty());
    }
    CHECK(sound.getRight() == midi.getX());
    CHECK(rig.placeOf(midi).x < rig.placeOf(rig.button("Close")).x);
}
