// The page for what somebody sets once, with its sections.

#include "QuickPage.h"
#include "files/FolderSettings.h"
#include "options/SettingsPage.h"
#include "sound/MidiSettings.h"
#include "shell/Picture.h"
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

    void open(const juce::String& section) { click(placeOf(button(section))); }
    // The part that names this folder, and says so when it is gone.
    juce::Component* folderPath(const juce::String& path)
    {
        const std::function<juce::Component*(juce::Component&)> find = [&](juce::Component& parent) {
            for (auto* child : parent.getChildren())
                if (auto* found = child->getTitle().contains(path) ? child : find(*child))
                    return found;
            return static_cast<juce::Component*>(nullptr);
        };
        return find(*partOf<FolderSettings>(page));
    }
};

const juce::String chooseText = juce::String::fromUTF8("Choose\xe2\x80\xa6");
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
    auto& folders = rig.button("Folders");
    for (auto* button : {&sound, &midi, &folders}) {
        CHECK(button->getHeight() == look::size::touchTarget);
        CHECK(button->getWidth() >= look::size::touchTarget);
        CHECK(rig.page.getComponentAt(rig.placeOf(*button)) == button);
        CHECK(button->getTooltip().isNotEmpty());
    }
    CHECK(sound.getRight() == midi.getX());
    CHECK(midi.getRight() == folders.getX());
    CHECK(rig.placeOf(folders).x < rig.placeOf(rig.button("Close")).x);
}

TEST_CASE("the section Folders shows where exports go, and chooses another folder or the usual one")
{
    SettingsRig rig;
    rig.open("Folders");
    CHECK(rig.folderPath("Exports: " + rig.folders.exports.getFullPathName()) != nullptr);
    CHECK_FALSE(rig.button("Usual folder").isEnabled());
    for (const auto& text : {chooseText, juce::String{"Usual folder"}}) {
        auto& button = rig.button(text);
        CHECK(button.getHeight() == look::size::touchTarget);
        CHECK(rig.page.getComponentAt(rig.placeOf(button)) == &button);
    }

    const auto mixes = rig.disk.folder.getChildFile("Mixes");
    REQUIRE(mixes.createDirectory().wasOk());
    rig.open(chooseText);
    rig.windows->choose(mixes);
    rig.settle();
    CHECK(rig.panel() == "Settings");
    CHECK(rig.folderPath("Exports: " + mixes.getFullPathName()) != nullptr);
    CHECK(rig.button("Usual folder").isEnabled());

    rig.open("Usual folder");
    CHECK(rig.folderPath("Exports: " + rig.folders.exports.getFullPathName()) != nullptr);
    CHECK_FALSE(rig.button("Usual folder").isEnabled());
}

TEST_CASE("the section Folders looks each time whether the folder is there, and says when it is gone")
{
    SettingsRig rig;
    const auto mixes = rig.disk.folder.getChildFile("Mixes");
    REQUIRE(mixes.createDirectory().wasOk());
    rig.open("Folders");
    rig.open(chooseText);
    rig.windows->choose(mixes);
    rig.settle();
    REQUIRE(mixes.deleteRecursively());
    rig.open("Sound");
    rig.open("Folders");
    CHECK(rig.folderPath("Not there. New exports go to the usual folder until it is back.") != nullptr);
    CHECK(rig.button("Usual folder").isEnabled());
    REQUIRE(mixes.createDirectory().wasOk());
    rig.open("Sound");
    rig.open("Folders");
    CHECK(rig.folderPath("Not there.") == nullptr);
}

// ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of the section Folders"
TEST_CASE("pictures of the section Folders")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    {
        SettingsRig rig;
        const auto save = [&](const juce::String& name) {
            for (const juce::Point size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                rig.page.setSize(size.x, size.y);
                const auto file =
                    juce::File{folder}.getChildFile("settings-" + name + "-" + juce::String(size.x) + ".png");
                CHECK(savePicture(rig.page, file).wasOk());
            }
        };
        rig.open("Folders");
        save("folders-usual");
        const auto mixes = rig.disk.folder.getChildFile("Band/Mixes of this year");
        REQUIRE(mixes.createDirectory().wasOk());
        rig.open(chooseText);
        rig.windows->choose(mixes);
        rig.settle();
        save("folders-chosen");
        REQUIRE(mixes.deleteRecursively());
        rig.desk.start();
        rig.settle();
        save("folders-question");
        rig.answer("OK");
        save("folders-gone");
        rig.wait(1100); // The page refuses clicks for a moment after a question.
        rig.open(chooseText);
        rig.windows->choose(mixes);
        rig.settle();
        save("folders-refused");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
