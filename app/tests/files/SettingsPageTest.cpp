// The page for what somebody sets once, with its sections.

#include "ChosenFolderRig.h"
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
    explicit SettingsRig(const BrowsedDisk& browsed = {}, const juce::PropertySet& settings = {})
        : QuickPage(browsed, std::nullopt, settings)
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
    // The buttons in the row for these files, such as "exports".
    juce::Button& choose(const juce::String& files) { return test::find(page, "Choose another folder for " + files); }
    juce::Button& usual(const juce::String& files) { return test::find(page, "Usual folder for " + files); }
    static juce::String nameOfRow(const juce::String& files)
    {
        return files.substring(0, 1).toUpperCase() + files.substring(1);
    }
    juce::File make(const juce::String& name) const
    {
        const auto made = disk.folder.getChildFile(name);
        REQUIRE(made.createDirectory().wasOk());
        return made;
    }
    void chooseFolder(const juce::String& files, const juce::File& chosen)
    {
        click(placeOf(choose(files)));
        windows->choose(chosen);
        settle();
    }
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

TEST_CASE("the section Folders has rows for songs, exports, sounds and presets, and each chooses another folder or the "
          "usual one")
{
    SettingsRig rig;
    rig.open("Folders");
    std::map<juce::String, juce::File> now{{"songs", rig.folders.songs},
                                           {"exports", rig.folders.exports},
                                           {"sounds", rig.folders.sounds},
                                           {"presets", rig.folders.effects}};
    const auto showsAll = [&] {
        for (const auto& [files, folder] : now)
            CHECK(rig.folderPath(rig.nameOfRow(files) + ": " + folder.getFullPathName()) != nullptr);
    };
    showsAll();
    for (const auto* files : {"songs", "exports", "sounds", "presets"}) {
        CAPTURE(files);
        CHECK_FALSE(rig.usual(files).isEnabled());
        for (auto* button : {&rig.choose(files), &rig.usual(files)}) {
            CHECK(button->getHeight() == look::size::touchTarget);
            CHECK(rig.page.getComponentAt(rig.placeOf(*button)) == button);
        }
        const auto chosen = rig.make("My " + juce::String{files});
        const auto before = std::exchange(now[files], chosen);
        rig.chooseFolder(files, chosen);
        CHECK(rig.panel() == "Settings");
        showsAll();
        CHECK(rig.usual(files).isEnabled());

        rig.click(rig.placeOf(rig.usual(files)));
        now[files] = before;
        showsAll();
        CHECK_FALSE(rig.usual(files).isEnabled());
    }
}

TEST_CASE("a folder that somebody chooses after the settings have closed counts all the same")
{
    SettingsRig rig;
    rig.open("Folders");
    const auto mixes = rig.make("Mixes");
    rig.click(rig.placeOf(rig.choose("exports")));
    REQUIRE(rig.windows->isOpen());
    rig.click(rig.placeOf(rig.button("Close")));
    REQUIRE(rig.panel() != "Settings");
    rig.windows->choose(mixes);
    rig.settle();
    CHECK(rig.desk.chosenFolders()[1]->places().chosen == mixes);
}

TEST_CASE("the section Folders looks each time whether the folder is there, and says when it is gone")
{
    SettingsRig rig;
    juce::String files;
    SUBCASE("songs")
    {
        files = "songs";
    }
    SUBCASE("exports")
    {
        files = "exports";
    }
    SUBCASE("sounds")
    {
        files = "sounds";
    }
    SUBCASE("presets")
    {
        files = "presets";
    }
    const auto chosen = rig.make("Chosen");
    rig.open("Folders");
    rig.chooseFolder(files, chosen);
    REQUIRE(chosen.deleteRecursively());
    rig.open("Sound");
    rig.open("Folders");
    CHECK(rig.folderPath("Not there. New " + files + " go to the usual folder until it is back.") != nullptr);
    CHECK(rig.usual(files).isEnabled());
    rig.make("Chosen");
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
        const auto saveOf = [&](SettingsRig& rig, const juce::String& name) {
            for (const juce::Point size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                rig.page.setSize(size.x, size.y);
                const auto file =
                    juce::File{folder}.getChildFile("settings-" + name + "-" + juce::String(size.x) + ".png");
                CHECK(savePicture(rig.page, file).wasOk());
            }
        };
        {
            // With folders as a person has them. They are nowhere, so that the test touches nobody's own ones.
            const auto isOnWindows = juce::File::getSeparatorChar() == '\\';
            const juce::String documents = isOnWindows ? "C:\\Users\\Kim\\Documents" : "/Users/Kim/Documents";
            juce::PropertySet settings;
            settings.setValue("files.chosenSongFolder",
                              juce::File{documents}.getChildFile("Band/Songs").getFullPathName());
            settings.setValue("files.chosenExportFolder",
                              juce::File{documents}.getChildFile("Band/Mixes of this year").getFullPathName());
            settings.setValue("files.chosenSoundFolder",
                              juce::File{documents}.getChildFile("Band/Sounds").getFullPathName());
            settings.setValue("files.chosenPresetFolder",
                              juce::File{documents}.getChildFile("Band/Presets").getFullPathName());
            auto& disk = test::newDisk();
            disk.insteadOfLook = [](const auto&) { return std::optional{Found::folder}; };
            SettingsRig rig{{.disk = disk}, settings};
            rig.open("Folders");
            saveOf(rig, "folders-chosen");
        }
        SettingsRig rig;
        const auto save = [&](const juce::String& name) { saveOf(rig, name); };
        rig.open("Folders");
        save("folders-usual");
        const auto songs = rig.make("Band/Songs"), mixes = rig.make("Band/Mixes of this year");
        rig.chooseFolder("songs", songs);
        rig.chooseFolder("exports", mixes);
        for (const auto& gone : {songs, mixes})
            REQUIRE(gone.deleteRecursively());
        rig.desk.start();
        rig.settle();
        save("folders-question");
        rig.answer("OK");
        save("folders-gone");
        rig.wait(1100); // The page refuses clicks for a moment after a question.
        rig.chooseFolder("exports", mixes);
        save("folders-refused");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
