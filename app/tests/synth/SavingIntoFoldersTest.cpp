#include "SynthRig.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
Instrument named(const std::string& name, double tune = 1)
{
    return {.name = name, .isDrum = false, .controls = {{"tune", tune}}};
}

// The page on "Plain" from Defaults, with a sound in each of the folders Bass and Drums.
struct SavingRig : SynthRig {
    SavingRig()
    {
        REQUIRE(own.save({named("Deep"), "Bass"}).ok());
        REQUIRE(own.save({named("Plain 1"), "Drums"}).ok());
        openPage();
    }

    void pressSaveAs()
    {
        test::press(page->titleRow(), "Save as");
        settle();
    }
    void pressSave()
    {
        test::press(page->titleRow(), "Save");
        settle();
    }
    void pressFolder(const juce::String& name)
    {
        test::press(*page, name);
        settle();
    }
    void type(const juce::String& name)
    {
        nameField().setText(name);
        settle();
    }

    juce::TextEditor& nameField() { return test::find<juce::TextEditor>(page->titleRow(), "Name of the sound"); }
    juce::String suggested() { return nameField().getText(); }
    bool isNaming() { return nameField().getParentComponent()->isVisible(); }
    bool isListShown() { return test::buttonNamed(*page, "Defaults").getParentComponent()->isShowing(); }

    std::string markedFolder()
    {
        std::string marked;
        for (const auto* name : {"Defaults", "Custom 1", "Bass", "Drums"})
            if (test::buttonNamed(*page, name).getToggleState())
                marked += name;
        return marked;
    }

    // Such as "Bass/Deep, Drums/Plain 1".
    std::string kept() const
    {
        juce::StringArray all;
        for (const auto& preset : own.all())
            all.add(preset.folder + "/" + preset.sound.name);
        return all.joinIntoString(", ").toStdString();
    }
};
} // namespace

TEST_CASE("Save as shows the folders, and takes no click on anything but the person's own")
{
    SavingRig rig;
    auto& controls = *rig.tile("tune")->getParentComponent();
    REQUIRE(controls.isVisible());
    rig.pressSaveAs();
    CHECK_FALSE(controls.isVisible());
    CHECK(rig.markedFolder() == "Custom 1");
    CHECK_FALSE(test::buttonNamed(*rig.page, "Defaults").isEnabled());
    CHECK(test::buttonNamed(*rig.page, "Drums").isEnabled());
    CHECK_FALSE(test::buttonNamed(*rig.page, "Show controls").isVisible());

    rig.pressFolder("Bass");
    CHECK(rig.markedFolder() == "Bass");
    CHECK_FALSE(test::buttonNamed(*rig.page, "Deep").isEnabled());

    SUBCASE("and a saved sound is in the marked one")
    {
        rig.pressSave();
        CHECK(rig.kept() == "Bass/Deep, Drums/Plain 1, Bass/Plain 1");
        CHECK(rig.shownSoundName() == "Plain 1");
    }
    SUBCASE("and Escape saves nothing")
    {
        CHECK(test::typeKey(rig.nameField(), juce::KeyPress{juce::KeyPress::escapeKey}));
        rig.settle();
        CHECK(rig.kept() == "Bass/Deep, Drums/Plain 1");
    }
    CHECK_FALSE(rig.isNaming());
    CHECK(controls.isVisible());
}

TEST_CASE("after Save as the list goes back to the folder of the sound in use")
{
    SavingRig rig;
    rig.page->show(SynthPage::Shows::sounds);
    REQUIRE(rig.markedFolder() == "Defaults");
    rig.pressSaveAs();
    rig.pressFolder("Drums");
    SUBCASE("which is where it was saved")
    {
        rig.pressSave();
        CHECK(rig.markedFolder() == "Drums");
    }
    SUBCASE("which is the old one when nothing was saved")
    {
        test::typeKey(rig.nameField(), juce::KeyPress{juce::KeyPress::escapeKey});
        rig.settle();
        CHECK(rig.markedFolder() == "Defaults");
    }
    CHECK(test::buttonNamed(*rig.page, "Defaults").isEnabled());
    CHECK(test::buttonNamed(*rig.page, "Show controls").isVisible());
}

TEST_CASE("the suggested name follows the marked folder until somebody types one")
{
    SavingRig rig;
    rig.pressSaveAs();
    CHECK(rig.suggested() == "Plain 1");
    rig.pressFolder("Drums");
    CHECK(rig.suggested() == "Plain 2");
    rig.pressFolder("Bass");
    CHECK(rig.suggested() == "Plain 1");

    rig.type("plain 1");
    rig.pressFolder("Drums");
    CHECK(rig.suggested() == "plain 1");
    test::buttonNamed(rig.page->titleRow(), "Replace");
    rig.pressFolder("Custom 1");
    CHECK(rig.suggested() == "plain 1");
    rig.pressSave();
    CHECK(rig.kept() == "Bass/Deep, Drums/Plain 1, /plain 1");
}

TEST_CASE("an own sound keeps its name and its folder")
{
    SavingRig rig;
    rig.instrument.load(named("Plain 1"), rig.presets.ownNumber({"Plain 1", "Drums"}));
    rig.settle();
    rig.instrument.set(test::smallTableControl("tune"), 7);
    rig.settle();
    rig.instrument.useFolder("Bass"); // Opened after that, which changes nothing for this sound.
    rig.pressSaveAs();
    CHECK(rig.markedFolder() == "Drums");
    CHECK(rig.suggested() == "Plain 1");
    test::buttonNamed(rig.page->titleRow(), "Replace");

    rig.pressFolder("Bass");
    CHECK(rig.suggested() == "Plain 1");
    rig.pressSave();
    CHECK(rig.kept() == "Bass/Deep, Drums/Plain 1, Bass/Plain 1");
    CHECK(rig.own.all()[1].sound == named("Plain 1")); // The one it was made from stays as it was.
}

TEST_CASE("a sound from Defaults goes into the own folder that was used last, also after a restart")
{
    SavingRig rig;
    const auto isMarkedAfterRestart = [&] {
        rig.closePage();
        OpenInstrument afterRestart{rig.app, test::smallTable(), rig.presets};
        return afterRestart.folderToSaveIn();
    };
    SUBCASE("because somebody has looked into it")
    {
        rig.page->show(SynthPage::Shows::sounds);
        rig.pressFolder("Drums");
        rig.pressFolder("Defaults");
        CHECK(isMarkedAfterRestart() == "Drums");
    }
    SUBCASE("because somebody has saved into it")
    {
        rig.pressSaveAs();
        rig.pressFolder("Bass");
        rig.pressSave();
        rig.instrument.load(test::smallPresets().front().sound);
        CHECK(isMarkedAfterRestart() == "Bass");
    }
    SUBCASE("but not because it was marked and nothing was saved")
    {
        rig.pressSaveAs();
        rig.pressFolder("Bass");
        test::typeKey(rig.nameField(), juce::KeyPress{juce::KeyPress::escapeKey});
        CHECK(isMarkedAfterRestart().empty());
    }
    SUBCASE("or into Custom 1 when that folder is gone")
    {
        rig.instrument.useFolder("Bass");
        REQUIRE(rig.own.remove({"Deep", "Bass"}).ok());
        CHECK(isMarkedAfterRestart() == "Bass"); // Empty now.
        rig.own.removeFolderIfEmpty("Bass");
        CHECK(isMarkedAfterRestart().empty());
    }
}
