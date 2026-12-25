#include "Rig.h"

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
