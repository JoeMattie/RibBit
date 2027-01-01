#include "KeyboardRig.h"

#include "files/SharedSettings.h"
#include "options/OptionsArea.h"

using namespace iconsequence;

namespace {

/// A settings file in a folder of its own, removed afterwards.
struct SettingsFile {
    SettingsFile() { REQUIRE(folder.createDirectory()); }
    ~SettingsFile() { folder.deleteRecursively(); }

    std::unique_ptr<juce::PropertiesFile> open() const
    {
        return std::make_unique<juce::PropertiesFile>(folder.getChildFile("test.settings"),
                                                      juce::PropertiesFile::Options{});
    }

    juce::File folder =
        juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("iConsequence toggles", "");
};

} // namespace

TEST_CASE("the toggles start as Louie decided")
{
    juce::PropertySet settings;
    const Toggles toggles(settings);
    CHECK_FALSE(toggles.isOn(Toggle::moveCursorAfterNote));
    CHECK(toggles.isOn(Toggle::pastedGapsErase));
    CHECK(toggles.isOn(Toggle::playFromPatternStart));
    CHECK(toggles.isOn(Toggle::hearTappedNote));
    CHECK(toggles.isOn(Toggle::hearStep));
    CHECK(toggles.isOn(Toggle::tapSwitchesInstrument));
    CHECK_FALSE(toggles.isOn(Toggle::velocityChangesSelection));
    CHECK_FALSE(toggles.isOn(Toggle::tapMovesPlayhead));
    CHECK_FALSE(toggles.isOn(Toggle::twoRowKeyboard));
    CHECK_FALSE(toggles.isOn(Toggle::recordingWipes));
    CHECK(toggles.playheadStyle() == PlayheadStyle::line);
    CHECK_FALSE(toggles.computerKeysPlayNotes());
}

TEST_CASE("every toggle and the playhead style survive a restart")
{
    const SettingsFile file;
    {
        const auto settings = file.open();
        Toggles toggles(*settings);
        for (const ToggleInfo& info : toggleTable())
            toggles.set(info.toggle, !info.onAtFirst);
        toggles.setPlayheadStyle(PlayheadStyle::dash);
        toggles.setComputerKeysPlayNotes(true);
    }
    const auto settings = file.open();
    const Toggles toggles(*settings);
    for (const ToggleInfo& info : toggleTable()) {
        INFO(info.key);
        CHECK(toggles.isOn(info.toggle) != info.onAtFirst);
    }
    CHECK(toggles.playheadStyle() == PlayheadStyle::dash);
    CHECK(toggles.computerKeysPlayNotes());
}

TEST_CASE("whoever had Two rows on in test 34 has it on under its new name, Keytar")
{
    const SettingsFile folder;
    const auto file = folder.folder.getChildFile("test 34.settings");
    REQUIRE(file.replaceWithText("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<PROPERTIES>\n"
                                 "  <VALUE name=\"options.twoRowKeyboard\" val=\"1\"/>\n</PROPERTIES>\n"));
    test::KeyboardRig rig{std::make_unique<SharedSettings>(file)};
    test::find<Piano>(rig.area, "Two rows of keys");
    OptionsArea options{rig.app};
    auto& keytar = test::find(options, "Keytar");
    CHECK(keytar.getButtonText() == "Keytar");
    CHECK(keytar.getToggleState());
    CHECK(keytar.getTooltip().startsWith("Keytar. Two rows of keys in place of the piano."));
}

TEST_CASE("Keytar accessibility switches the visible keys and the note written by S")
{
    test::KeyboardRig rig;
    OptionsArea options{rig.app};
    auto& strip = test::find(rig.area, "Keytar");
    auto& option = test::find(options, "Keytar");
    auto& keys = rig.piano();
    const auto toggle = [](juce::Component& button) {
        REQUIRE(button.createAccessibilityHandler()->getActions().invoke(juce::AccessibilityActionType::toggle));
    };

    rig.app.toggles.setComputerKeysPlayNotes(true);
    rig.app.toggles.setRootAndScale({.root = 0, .scale = Scale::major});
    test::click(rig.area, "Octave up");
    toggle(option);
    test::click(rig.area, "Scale only");
    toggle(option);

    bool pianoSelected = rig.area.showsPiano();
    rig.area.onSurfaceChange = [&] { pianoSelected = rig.area.showsPiano(); };
    int step = 0;
    const auto check = [&](bool keytar, const juce::String& pitch) {
        CAPTURE(step);
        CHECK(strip.getToggleState() == keytar);
        CHECK(option.getToggleState() == keytar);
        CHECK(keys.isVisible());
        CHECK(pianoSelected == !keytar);
        CHECK(keys.getTitle() == (keytar ? "Two rows of keys" : "Piano keys"));
        rig.app.workspace.tapSlot({0, step});
        REQUIRE(rig.type('S'));
        rig.letGo();
        REQUIRE(rig.noteAt(0, step));
        CHECK(piano::nameOf(rig.noteAt(0, step)->pitch) == pitch);
        ++step;
    };
    check(false, "C#2");
    SUBCASE("turn Keytar on in the strip and off in Options")
    {
        toggle(strip);
        check(true, "F-2");
        toggle(option);
        check(false, "C#2");
    }
    SUBCASE("turn Keytar on in Options and off in the strip")
    {
        toggle(option);
        check(true, "F-2");
        toggle(strip);
        check(false, "C#2");
    }
}

TEST_CASE("a playhead style that this version does not know becomes the line")
{
    juce::PropertySet settings;
    for (const auto* name :
         {"sparkles", "lineBehindNotes", "lineInFrontOfNotes"}) { // The first test release had two lines.
        settings.setValue("options.playheadStyle", name);
        CHECK(Toggles(settings).playheadStyle() == PlayheadStyle::line);
    }
}

TEST_CASE("toggles are not part of the song")
{
    test::Rig rig;
    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
    rig.app.toggles.setPlayheadStyle(PlayheadStyle::dash);
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK_FALSE(rig.app.editor.hasUnsavedChanges());
}
