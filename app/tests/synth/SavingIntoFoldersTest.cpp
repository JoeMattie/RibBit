#include "SynthRig.h"
#include "synth/ToText.h"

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
        for (const auto* name : {"This song", "Defaults", "Custom 1", "Bass", "Drums"})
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
    CHECK(rig.markedFolder() == "This song");
    CHECK_FALSE(test::buttonNamed(*rig.page, "Defaults").isEnabled());
    CHECK(test::buttonNamed(*rig.page, "Drums").isEnabled());
    CHECK_FALSE(test::buttonNamed(*rig.page, "Edit").isVisible());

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

TEST_CASE("Save as begins with the own folder that is open in the list, and otherwise with This song")
{
    SavingRig rig;
    const auto beginsWith = [&] {
        rig.pressSaveAs();
        const auto marked = rig.markedFolder();
        CHECK(rig.suggested() == (marked == "Drums" ? "Plain 2" : "Plain 1"));
        return marked;
    };
    const auto cancel = [&] {
        test::typeKey(rig.nameField(), juce::KeyPress{juce::KeyPress::escapeKey});
        rig.settle();
    };
    rig.page->show(SynthPage::Shows::sounds);
    for (const std::string open : {"Bass", "Drums", "Defaults", "This song", "Custom 1"}) {
        CAPTURE(open);
        rig.pressFolder(open);
        CHECK(beginsWith() == (open == "Defaults" ? "This song" : open));
        cancel();
    }
    rig.pressFolder("Bass");
    rig.page->show(SynthPage::Shows::controls); // Now no folder is in view.
    CHECK(beginsWith() == "This song");
    cancel();

    rig.page->show(SynthPage::Shows::sounds);
    rig.pressFolder("Custom 1"); // Without any sound, so its words say that Save as can put one in there.
    rig.pressSaveAs();
    rig.pressSave();
    CHECK(rig.kept() == "Bass/Deep, Drums/Plain 1, /Plain 1");
    CHECK(rig.app.editor.song().savedSounds.empty());
}

TEST_CASE("the heading above the sounds has the name of an own folder as it was typed")
{
    const std::string name = "L\xc3\xb6we & Bass";
    CHECK(SoundList::headingOf({SoundFolder::Kind::own, name}, 1) == toText(name) + ", 1 SOUND");
    CHECK(SoundList::headingOf({SoundFolder::Kind::own}, 0) == "Custom 1, 0 SOUNDS");
    CHECK(SoundList::headingOf({}, 2) == "DEFAULTS, 2 SOUNDS");
    CHECK(SoundList::headingOf({SoundFolder::Kind::song}, 3) == "SAVED, 3 SOUNDS");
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
    CHECK(test::buttonNamed(*rig.page, "Edit").isVisible());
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

TEST_CASE("an own sound keeps its name in every folder where that is free")
{
    SavingRig rig;
    rig.instrument.load(named("Plain 1"), rig.presets.ownNumber({"Plain 1", "Drums"}));
    rig.settle();
    rig.instrument.set(test::smallTableControl("tune"), 7);
    rig.settle();
    rig.pressSaveAs();
    CHECK(rig.markedFolder() == "This song");
    CHECK(rig.suggested() == "Plain 1");
    rig.pressFolder("Drums");
    CHECK(rig.suggested() == "Plain 1"); // To save it again.
    test::buttonNamed(rig.page->titleRow(), "Replace");

    rig.pressFolder("Bass");
    CHECK(rig.suggested() == "Plain 1");
    rig.pressSave();
    CHECK(rig.kept() == "Bass/Deep, Drums/Plain 1, Bass/Plain 1");
    CHECK(rig.own.all()[1].sound == named("Plain 1")); // The one it was made from stays as it was.
}
