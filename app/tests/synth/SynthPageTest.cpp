#include "SynthRig.h"
#include "shell/Picture.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

TEST_CASE("the arrows beside the name step through the presets")
{
    SynthRig rig;
    rig.openPage();
    test::press(rig.page->titleRow(), "Next sound");
    rig.settle();
    CHECK(rig.sound() == test::smallPresets()[1].sound);
    CHECK(rig.shownSoundName() == "Low");
    CHECK(rig.app.editor.undo());
    rig.settle();
    CHECK(rig.sound() == test::smallPresets()[0].sound);
}

TEST_CASE("an instrument can get another sound, and its notes stay")
{
    SynthRig rig;
    rig.put(2, 3, test::noteWith(48));
    const auto pattern = rig.app.workspace.shownPattern();
    rig.openPage();
    test::press(rig.page->titleRow(), "Next sound");
    CHECK(rig.sound() == test::smallPresets()[1].sound);
    CHECK(rig.app.workspace.shownPattern() == pattern);
}

TEST_CASE("a changed sound says so")
{
    SynthRig rig;
    rig.openPage();
    rig.instrument.set(test::smallTableControl("tune"), 3);
    rig.settle();
    CHECK(rig.shownSoundName() == "Plain (changed)");
    rig.instrument.set(test::smallTableControl("tune"), 0);
    rig.settle();
    CHECK(rig.shownSoundName() == "Plain");
}

TEST_CASE("save as keeps the sound under the name that was typed")
{
    SynthRig rig;
    rig.openPage();
    rig.instrument.set(test::smallTableControl("tune"), 3);
    rig.settle();
    test::press(rig.page->titleRow(), "Save as");
    auto& name = test::find<juce::TextEditor>(rig.page->titleRow(), "Name of the sound");
    CHECK(name.getText() == "Plain 2");

    SUBCASE("with a free name")
    {
        name.setText("Mine");
        rig.settle();
        test::press(rig.page->titleRow(), "Save");
        REQUIRE(rig.own.all().size() == 1);
        CHECK(rig.own.all()[0].name == "Mine");
        CHECK(rig.sound() == rig.own.all()[0]);
        CHECK(test::smallPresets()[0].sound.controls.empty());
    }
    SUBCASE("but not with the name of a built-in one")
    {
        name.setText("Thud");
        rig.settle();
        CHECK_FALSE(rig.inTitle("Save").isEnabled());
        name.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK(rig.own.all().empty());
    }
    SUBCASE("and Escape only leaves the name, not the page")
    {
        CHECK(name.getParentComponent()->isVisible());
        CHECK(test::typeKey(name, juce::KeyPress{juce::KeyPress::escapeKey}));
        rig.settle();
        CHECK_FALSE(name.getParentComponent()->isVisible());
        CHECK(rig.own.all().empty());
    }
}

TEST_CASE("the list loads a sound and stays open for another")
{
    SynthRig rig;
    REQUIRE(rig.own.save({.name = "Mine", .isDrum = false, .controls = {{"tune", 5.0}}}).ok());
    rig.openPage(SynthPage::Shows::sounds);
    const auto areControlsShown = [&] { return rig.tile("tune")->getParentComponent()->isVisible(); };
    CHECK_FALSE(areControlsShown());
    test::press(*rig.page, "Thud");
    rig.settle();
    CHECK(rig.sound() == test::smallPresets()[2].sound);
    test::press(*rig.page, "Mine");
    rig.settle();
    CHECK(rig.sound() == rig.own.all()[0]);
    CHECK(rig.app.editor.song().instruments.size() == 1);

    test::press(*rig.page, "Show controls");
    CHECK(areControlsShown());
}

TEST_CASE("deleting an own preset needs two taps and leaves the song alone")
{
    SynthRig rig;
    REQUIRE(rig.own.save({.name = "Mine", .isDrum = false, .controls = {}}).ok());
    rig.openPage(SynthPage::Shows::sounds);
    test::press(*rig.page, "Mine");
    rig.settle();
    test::press(*rig.page, "Delete");
    CHECK(rig.own.all().size() == 1);
    test::press(*rig.page, "Really delete?");
    CHECK(rig.own.all().empty());
    CHECK(rig.sound().name == "Mine");
}

TEST_CASE("instruments are chosen, copied and added")
{
    SynthRig rig;
    rig.openPage();
    auto& title = rig.page->titleRow();
    CHECK_FALSE(test::buttonNamed(title, "Previous instrument").isEnabled());

    test::press(title, "Copy");
    rig.settle();
    CHECK(rig.app.workspace.instrument() == InstrumentNumber{2});
    CHECK(rig.app.editor.song().instruments.size() == 2);
    CHECK(rig.app.editor.song().instruments[0] == rig.app.editor.song().instruments[1]);

    test::press(title, "Next instrument"); // The empty slot, which shows the sounds to choose from.
    rig.settle();
    CHECK(rig.instrument.isEmptySlot());
    CHECK_FALSE(rig.inTitle("Hold to hear").isEnabled());
    test::press(*rig.page, "Thud");
    rig.settle();
    CHECK(rig.app.editor.song().instruments.size() == 3);
    CHECK(rig.app.editor.song().instruments[2] == test::smallPresets()[2].sound);
    CHECK_FALSE(rig.instrument.isEmptySlot());
}

TEST_CASE("undo that takes the open instrument away opens the last one that is left")
{
    SynthRig rig;
    rig.openPage();
    test::press(rig.page->titleRow(), "Copy");
    rig.settle();
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.app.workspace.instrument() == InstrumentNumber{1});
}

TEST_CASE("another instrument ends the drag that was going on")
{
    SynthRig rig;
    rig.instrument.addCopy();
    rig.openPage();
    Pointer pointer{*rig.tile("tune")};
    pointer.press();
    pointer.moveBy(0, -60);
    rig.app.workspace.setInstrument(InstrumentNumber{1});
    pointer.moveBy(0, -60);
    pointer.release();
    CHECK(rig.sound() == test::smallPresets()[0].sound);
}

TEST_CASE("the drum mark changes nothing else")
{
    SynthRig rig;
    rig.openPage();
    auto& drum = rig.inTitle("Drum");
    drum.setToggleState(true, juce::sendNotificationSync);
    CHECK(rig.sound().isDrum);
    CHECK(rig.sound().controls.empty());
}

TEST_CASE("the strip opens the page, and closing it in the middle of anything is safe")
{
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView view{model};
    const auto press = [&](const juce::String& title) {
        test::press(view, title);
        test::deliverMessages();
    };
    press("Edit");
    auto& page = test::find<SynthPage>(view, "Edit instrument");
    CHECK(page.getWidth() == 1248);
    CHECK(page.titleRow().getHeight() == look::size::touchTarget);

    SUBCASE("a drag")
    {
        auto& tile = test::find<ControlTile>(view, "Envelope Attack");
        Pointer pointer{tile};
        pointer.press();
        pointer.moveBy(0, -60);
    }
    SUBCASE("typing a value")
    {
        test::find<ControlTile>(view, "Envelope Attack").startTyping("5");
    }
    SUBCASE("naming a sound")
    {
        press("Save as");
    }
    press("Close");
    press("Edit");
    press("Close");
}

// Draws the page with a drum, a bass and a chord sound when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_synth_tests -tc="pictures*"
TEST_CASE("pictures of the page")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;

    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    const auto sounds = juce::StringArray{"Kick", "Buzz Bass", "Major Pad"};
    for (const auto size : {juce::Point{768, 480}, juce::Point{1280, 800}}) {
        AppModel model{std::make_unique<juce::PropertySet>()};
        PageView view{model};
        view.setSize(size.x, size.y);
        bool isListShown = false;
        const auto save = [&](const juce::String& name) {
            test::deliverMessages();
            const auto file = juce::File{folder}.getChildFile(name + "-" + juce::String(size.x) + ".png");
            CHECK(savePicture(view, file).wasOk());
        };
        const auto switchView = [&] {
            auto& page = test::find<SynthPage>(view, "Edit instrument");
            page.show(isListShown ? SynthPage::Shows::controls : SynthPage::Shows::sounds);
            isListShown = !isListShown;
        };
        save("strip");
        test::press(view, "Edit");
        for (const auto& sound : sounds) {
            switchView();
            test::press(view, sound);
            if (sound == sounds[0])
                save("list");
            switchView();
            save(sound);
        }
        test::press(view, "Save as");
        save("naming");
    }
}
