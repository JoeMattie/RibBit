#include "../ButtonLook.h"
#include "../DoubleClickTime.h"
#include "../HiddenWindow.h"
#include "../PressClock.h"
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
    const auto slots = rig.app.workspace.shownSlots();
    rig.openPage();
    test::press(rig.page->titleRow(), "Next sound");
    CHECK(rig.sound() == test::smallPresets()[1].sound);
    CHECK(rig.app.workspace.shownSlots() == slots);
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
    rig.pressSaveAs();
    auto& name = test::find<juce::TextEditor>(rig.page->titleRow(), "Name of the sound");
    CHECK(name.getText() == "Plain 1");

    SUBCASE("with a free name")
    {
        name.setText("Mine");
        rig.settle();
        test::press(rig.page->titleRow(), "Save");
        REQUIRE(rig.own.all().size() == 1);
        CHECK(rig.own.all()[0].sound.name == "Mine");
        CHECK(rig.sound() == rig.own.all()[0].sound);
        CHECK(test::smallPresets()[0].sound.controls.empty());
    }
    SUBCASE("with the name of a built-in one, which stays as it is")
    {
        name.setText("Plain");
        rig.settle();
        name.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        REQUIRE(rig.own.all().size() == 1);
        CHECK(rig.instrument.preset()->isOwn());
        CHECK(rig.shownSoundName() == "Plain");
        rig.page->show(SynthPage::Shows::sounds);
        test::press(*rig.page, "Defaults");
        test::press(*rig.page, "Plain");
        rig.settle();
        CHECK_FALSE(rig.instrument.preset()->isOwn());
        CHECK(rig.valueOf("tune") == 0);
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
    REQUIRE(rig.own.save({{.name = "Mine", .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.openPage(SynthPage::Shows::sounds);
    const auto areControlsShown = [&] { return rig.tile("tune")->getParentComponent()->isVisible(); };
    CHECK_FALSE(areControlsShown());
    test::press(*rig.page, "Thud");
    rig.settle();
    CHECK(rig.sound() == test::smallPresets()[2].sound);
    rig.pressInList("Mine");
    rig.settle();
    CHECK(rig.sound() == rig.own.all()[0].sound);
    CHECK(rig.app.editor.song().instruments.size() == 1);

    test::press(*rig.page, "Edit");
    CHECK(areControlsShown());
}

TEST_CASE("own presets that arrive while the page is open appear in the list")
{
    SynthRig rig;
    rig.openPage(SynthPage::Shows::sounds);
    REQUIRE(rig.own.save({{.name = "Mine", .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.own.changes.sendChangeMessage(); // As when the files have been read.
    rig.settle();
    rig.pressInList("Mine");
    CHECK(rig.valueOf("tune") == 5);
}

TEST_CASE("an own sound that arrives while its name is suggested makes the button say Replace")
{
    SynthRig rig;
    rig.openPage();
    auto& title = rig.page->titleRow();
    rig.pressSaveAs();
    auto& name = test::find<juce::TextEditor>(title, "Name of the sound");
    REQUIRE(name.getText() == "Plain 1");
    REQUIRE(rig.own.save({{.name = "Plain 1", .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.own.changes.sendChangeMessage(); // As when the files have been read.
    rig.settle();

    auto& replace = dynamic_cast<juce::TextButton&>(test::buttonNamed(title, "Replace"));
    CHECK(test::pointsUnlikeUsual(replace) > 100);
    name.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
    rig.settle();
    CHECK(rig.own.all().size() == 1);
    CHECK(std::get<double>(rig.own.all()[0].sound.controls.at("tune")) == 5.0);

    test::waitInRealTime(600);
    test::press(title, "Replace");
    rig.settle();
    CHECK(rig.own.all().size() == 1);
    CHECK_FALSE(rig.own.all()[0].sound.controls.contains("tune"));
}

TEST_CASE("a click on Save writes nothing when the name has been taken a moment ago")
{
    SynthRig rig;
    rig.openPage();
    auto& title = rig.page->titleRow();
    rig.pressSaveAs();
    auto& name = test::find<juce::TextEditor>(title, "Name of the sound");
    REQUIRE(name.getText() == "Plain 1");
    REQUIRE(rig.own.save({{.name = "Plain 1", .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.own.changes.sendChangeMessage(); // Not delivered to the page yet.

    test::press(title, "Save");
    CHECK(name.getParentComponent()->isVisible());
    auto& replace = dynamic_cast<juce::TextButton&>(test::buttonNamed(title, "Replace"));
    CHECK(test::pointsUnlikeUsual(replace) > 100);
    CHECK(rig.own.all().size() == 1);
    CHECK(std::get<double>(rig.own.all()[0].sound.controls.at("tune")) == 5.0);

    test::letTimeGoBy(600);
    test::press(title, "Replace");
    rig.settle();
    CHECK(rig.own.all().size() == 1);
    CHECK_FALSE(rig.own.all()[0].sound.controls.contains("tune"));
}

TEST_CASE("a press on Save that turns into Replace while it is held writes nothing")
{
    SynthRig rig;
    rig.openPage();
    auto& title = rig.page->titleRow();
    rig.pressSaveAs();
    auto& name = test::find<juce::TextEditor>(title, "Name of the sound");
    REQUIRE(name.getText() == "Plain 1");
    auto& button = test::buttonNamed(title, "Save");
    test::HiddenWindow window{title};
    window.press(button, 1000);

    REQUIRE(rig.own.save({{.name = "Plain 1", .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.own.changes.sendChangeMessage(); // As when the files have been read.
    rig.settle();
    CHECK(button.getButtonText() == "Replace");
    window.release(button, 1050);
    rig.settle();

    CHECK(name.getParentComponent()->isVisible());
    CHECK(button.getButtonText() == "Replace");
    CHECK(test::pointsUnlikeUsual(dynamic_cast<juce::TextButton&>(button)) > 100);
    CHECK(rig.own.all().size() == 1);
    REQUIRE(rig.own.all()[0].sound.controls.contains("tune"));
    CHECK(std::get<double>(rig.own.all()[0].sound.controls.at("tune")) == 5.0);
}

TEST_CASE("a press that began before the warning writes nothing, however long it is held")
{
    for (const auto leavesButton : {false, true}) {
        CAPTURE(leavesButton);
        SynthRig rig;
        rig.openPage();
        auto& title = rig.page->titleRow();
        rig.pressSaveAs();
        auto& button = dynamic_cast<juce::Button&>(test::buttonNamed(title, "Save"));
        test::HiddenWindow window{title};
        // JUCE asks where the real mouse is, so only a pen can leave the button here.
        using Source = juce::MouseInputSource::InputSourceType;
        const auto source = leavesButton ? Source::pen : Source::mouse;
        window.release(button, 900, {}, source); // JUCE loses the first thing that a new pen does.
        window.press(button, 1000, {}, source);
        REQUIRE(button.isDown());
        const Instrument other{.name = "Plain 1", .isDrum = false, .controls = {{"tune", 5.0}}};
        REQUIRE(rig.own.save({other}).ok());
        rig.own.changes.sendChangeMessage(); // As when the files have been read.
        rig.settle();
        REQUIRE(button.getButtonText() == "Replace");

        if (leavesButton) {
            window.press(button, 1100, {0, button.getHeight()}, source);
            REQUIRE_FALSE(button.isDown());
        }
        test::letTimeGoBy(600);
        if (leavesButton) {
            window.press(button, 1700, {}, source);
            REQUIRE(button.isDown());
        }
        window.release(button, 1800, {}, source);
        rig.settle();
        CHECK(rig.own.all()[0].sound == other);

        window.click(button, 3000, {}, source); // The next press has seen it.
        rig.settle();
        CHECK(rig.own.all().size() == 1);
        CHECK_FALSE(rig.own.all()[0].sound == other);
    }
}

TEST_CASE("a double click on Save when the page has not heard of the change yet writes nothing")
{
    SynthRig rig;
    rig.openPage();
    auto& title = rig.page->titleRow();
    rig.pressSaveAs();
    auto& name = test::find<juce::TextEditor>(title, "Name of the sound");
    REQUIRE(name.getText() == "Plain 1");
    REQUIRE(rig.own.save({{.name = "Plain 1", .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.own.changes.sendChangeMessage(); // Not delivered to the page yet.
    auto& button = test::buttonNamed(title, "Save");
    test::HiddenWindow window{title};
    window.click(button, 1000);
    window.click(button, 1100);
    rig.settle();

    CHECK(name.getParentComponent()->isVisible());
    CHECK(button.getButtonText() == "Replace");
    CHECK(test::pointsUnlikeUsual(dynamic_cast<juce::TextButton&>(button)) > 100);
    CHECK(rig.own.all().size() == 1);
    REQUIRE(rig.own.all()[0].sound.controls.contains("tune"));
    CHECK(std::get<double>(rig.own.all()[0].sound.controls.at("tune")) == 5.0);
}

TEST_CASE("a click on Replace right after the warning shows writes nothing, and a later one replaces")
{
    SynthRig rig;
    rig.openPage();
    auto& title = rig.page->titleRow();
    rig.pressSaveAs();
    auto& name = test::find<juce::TextEditor>(title, "Name of the sound");
    REQUIRE(name.getText() == "Plain 1");
    REQUIRE(rig.own.save({{.name = "Plain 1", .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.own.changes.sendChangeMessage(); // As when the files have been read.
    rig.settle();
    auto& replace = dynamic_cast<juce::TextButton&>(test::buttonNamed(title, "Replace"));
    test::HiddenWindow window{title};
    window.click(replace, 1000);
    rig.settle();

    CHECK(name.getParentComponent()->isVisible());
    CHECK(test::pointsUnlikeUsual(replace) > 100);
    CHECK(rig.own.all().size() == 1);
    REQUIRE(rig.own.all()[0].sound.controls.contains("tune"));
    CHECK(std::get<double>(rig.own.all()[0].sound.controls.at("tune")) == 5.0);

    test::letTimeGoBy(600);
    window.click(replace, 2000);
    rig.settle();
    CHECK(rig.own.all().size() == 1);
    CHECK_FALSE(rig.own.all()[0].sound.controls.contains("tune"));
}

TEST_CASE("a click on Replace writes nothing right after the warning is about another sound or is back")
{
    SynthRig rig;
    for (const auto* name : {"C", "D"})
        REQUIRE(rig.own.save({{.name = name, .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.openPage();
    auto& title = rig.page->titleRow();
    auto& name = test::find<juce::TextEditor>(title, "Name of the sound");
    const auto type = [&](const char* text) {
        name.setText(text);
        rig.settle();
    };
    rig.pressSaveAs();
    type("C");
    test::letTimeGoBy(600);

    SUBCASE("another name that is taken as well")
    {
        type("D");
    }
    SUBCASE("the same name, after Cancel")
    {
        test::press(title, "Cancel");
        rig.pressSaveAs();
        type("C");
    }
    auto& replace = test::buttonNamed(title, "Replace");
    test::HiddenWindow window{title};
    const auto before = rig.own.all();
    window.click(replace, 1000);
    rig.settle();
    CHECK(name.getParentComponent()->isVisible());
    CHECK(rig.own.all()[0].sound == before[0].sound);
    CHECK(rig.own.all()[1].sound == before[1].sound);
}

TEST_CASE("choosing the sound that is there already is no step for Undo, and Redo stays")
{
    SynthRig rig;
    REQUIRE(rig.own.save({{.name = "Mine", .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.openPage(SynthPage::Shows::sounds);
    juce::String chosen;
    SUBCASE("a built-in one")
    {
        chosen = "Low";
    }
    SUBCASE("one of the person's own")
    {
        chosen = "Mine";
    }
    const auto choose = [&] {
        rig.pressInList(chosen);
        rig.settle();
    };
    choose();
    REQUIRE(rig.app.editor.undo());
    CHECK_FALSE(rig.app.editor.canUndo());
    REQUIRE(rig.app.editor.redo());

    rig.instrument.set(test::smallTableControl("tune"), 7);
    REQUIRE(rig.app.editor.undo());
    rig.settle();
    const auto before = rig.app.editor.snapshot();
    choose();
    CHECK(rig.app.editor.snapshot() == before); // Not even another song with the same contents.
    REQUIRE(rig.app.editor.canRedo());
    REQUIRE(rig.app.editor.redo());
    rig.settle();
    REQUIRE(rig.valueOf("tune") == 7);

    choose(); // A control was turned, so this brings the sound back.
    CHECK(rig.shownSoundName() == chosen);
    CHECK(rig.valueOf("tune") == (chosen == "Mine" ? 5 : -12));
    REQUIRE(rig.app.editor.undo()); // In one step.
    CHECK(rig.valueOf("tune") == 7);
}

TEST_CASE("deleting an own preset needs two taps and leaves the song alone")
{
    SynthRig rig;
    REQUIRE(rig.own.save({{.name = "Mine", .isDrum = false, .controls = {}}}).ok());
    rig.openPage(SynthPage::Shows::sounds);
    rig.pressInList("Mine");
    rig.settle();
    test::press(*rig.page, "Delete");
    CHECK(rig.own.all().size() == 1);
    test::letTimeGoBy(600);
    test::press(*rig.page, test::reallyDelete("Mine"));
    CHECK(rig.own.all().empty());
    CHECK(rig.sound().name == "Mine");
}

namespace {
// The list of sounds with two of the person's own, A and B, and A in use.
struct TwoOwnSounds : SynthRig {
    TwoOwnSounds()
    {
        for (const auto* name : {"A", "B"})
            REQUIRE(own.save({{.name = name, .isDrum = false, .controls = {}}}).ok());
        openPage(SynthPage::Shows::sounds);
        pressInList("A");
        settle();
    }

    juce::String ownNames() const
    {
        juce::StringArray names;
        for (const auto& preset : own.all())
            names.add(preset.sound.name);
        return names.joinIntoString(" ");
    }

    // Up to the warning that this replaces the sound with that name.
    void saveAsUpToReplace(const juce::String& name)
    {
        pressSaveAs();
        nameField().setText(name);
        settle();
    }

    juce::TextEditor& nameField() { return test::find<juce::TextEditor>(page->titleRow(), "Name of the sound"); }
    bool isNaming() { return nameField().getParentComponent()->isVisible(); }
};
} // namespace

TEST_CASE("a Replace click with no press seen waits for the warning")
{
    TwoOwnSounds rig;
    rig.instrument.set(test::smallTableControl("tune"), 3);
    rig.settle();
    rig.saveAsUpToReplace("A");
    auto& replace = dynamic_cast<juce::TextButton&>(test::buttonNamed(rig.page->titleRow(), "Replace"));
    replace.onClick(); // The page did not see a press begin, so the warning has only just shown.
    rig.settle();
    CHECK(rig.isNaming());
    CHECK_FALSE(rig.own.all()[0].sound.controls.contains("tune"));

    test::letTimeGoBy(600);
    replace.onClick();
    rig.settle();
    CHECK_FALSE(rig.isNaming());
    REQUIRE(rig.own.all()[0].sound.controls.contains("tune"));
    CHECK(std::get<double>(rig.own.all()[0].sound.controls.at("tune")) == 3.0);
}

TEST_CASE("a rename to a name that has just been taken does nothing")
{
    TwoOwnSounds rig;
    test::press(*rig.page, "Rename");
    rig.nameField().setText("C");
    rig.settle();
    REQUIRE(rig.own.save({Instrument{.name = "C", .isDrum = false, .controls = {}}}).ok());
    rig.own.changes.sendChangeMessage(); // As when the files have been read.
    auto& rename = dynamic_cast<juce::TextButton&>(test::buttonNamed(rig.page->titleRow(), "Rename"));

    SUBCASE("after the page heard of it")
    {
        rig.settle();
        CHECK_FALSE(rename.isEnabled());
    }
    SUBCASE("before the page heard of it")
    {
        REQUIRE(rename.isEnabled());
    }
    rename.onClick();
    rig.settle();
    CHECK(rig.isNaming());
    CHECK_FALSE(rename.isEnabled());
    CHECK(rig.ownNames() == "A B C");
    CHECK(rig.sound().name == "A");
}

TEST_CASE("agreeing to delete one own sound never deletes another")
{
    TwoOwnSounds rig;
    test::press(*rig.page, "Delete");
    test::letTimeGoBy(600);
    test::press(*rig.page, "B");

    SUBCASE("chosen a while before")
    {
        rig.settle();
        CHECK(test::buttonNamed(*rig.page, "Delete").isVisible()); // It has to be asked again.
    }
    SUBCASE("chosen so recently that the page has not heard of it")
    {
        test::press(*rig.page, test::reallyDelete("A"));
    }
    CHECK(rig.ownNames() == "A B");

    rig.settle();
    test::press(*rig.page, "Delete");
    test::letTimeGoBy(600);
    test::press(*rig.page, test::reallyDelete("B"));
    CHECK(rig.ownNames() == "A");
}

TEST_CASE("a name that is typed for one sound is never given to another")
{
    TwoOwnSounds rig;
    const auto typeNameAndChooseAnotherSound = [&](const juce::String& accept) {
        rig.nameField().setText("C");
        rig.settle();
        REQUIRE(rig.isNaming());
        rig.instrument.loadNext(1);
        SUBCASE("a while before")
        {
            rig.settle();
        }
        SUBCASE("so recently that the page has not heard of it")
        {
            test::press(rig.page->titleRow(), accept);
        }
        CHECK_FALSE(rig.isNaming());
        CHECK(rig.ownNames() == "A B");
        CHECK(rig.sound().name == "B");
    };
    SUBCASE("renaming")
    {
        test::press(*rig.page, "Rename");
        typeNameAndChooseAnotherSound("Rename");
    }
    SUBCASE("saving as")
    {
        rig.pressSaveAs();
        typeNameAndChooseAnotherSound("Save");
    }
}

TEST_CASE("turning a control while a name is typed keeps the name")
{
    TwoOwnSounds rig;
    rig.pressSaveAs();
    rig.nameField().setText("C");
    rig.instrument.set(test::smallTableControl("tune"), 3);
    rig.settle();
    REQUIRE(rig.isNaming());
    test::press(rig.page->titleRow(), "Save");
    CHECK(rig.ownNames() == "A B C");
    CHECK(rig.valueOf("tune") == 3);
}

TEST_CASE("the list loads an own sound as it was saved last")
{
    TwoOwnSounds rig;
    rig.instrument.set(test::smallTableControl("tune"), 3);
    rig.settle();
    rig.saveAsUpToReplace("A");
    test::letTimeGoBy(600);
    test::press(rig.page->titleRow(), "Replace");
    rig.settle();
    test::press(*rig.page, "B");
    rig.settle();
    CHECK(rig.valueOf("tune") == 0);
    test::press(*rig.page, "A");
    CHECK(rig.valueOf("tune") == 3);
}

TEST_CASE("Return and Escape never replace an own sound, and a click on Replace does")
{
    TwoOwnSounds rig;
    rig.instrument.set(test::smallTableControl("tune"), 3);
    rig.settle();
    rig.saveAsUpToReplace("A");
    const juce::KeyPress returnKey{juce::KeyPress::returnKey};
    const auto tuneIn = [&](size_t which) { return rig.own.all()[which].sound.controls.contains("tune"); };
    bool replaces = false;
    SUBCASE("Return, with the name that was there")
    {
        rig.nameField().keyPressed(returnKey);
    }
    SUBCASE("Return right after the last letter")
    {
        rig.nameField().setText("C");
        rig.settle();
        rig.nameField().setText("B");
        rig.nameField().keyPressed(returnKey);
    }
    SUBCASE("Escape")
    {
        CHECK(test::typeKey(rig.nameField(), juce::KeyPress{juce::KeyPress::escapeKey}));
    }
    SUBCASE("a click")
    {
        test::letTimeGoBy(600);
        test::press(rig.page->titleRow(), "Replace");
        replaces = true;
    }
    rig.settle();
    CHECK(rig.ownNames() == "A B");
    CHECK(tuneIn(0) == replaces);
    CHECK_FALSE(tuneIn(1));
}

TEST_CASE("Return and Escape never delete an own sound, unless somebody goes to Really delete? first")
{
    TwoOwnSounds rig;
    test::HiddenWindow window{*rig.page};
    auto& remove = test::buttonNamed(*rig.page, "Delete");
    const auto type = [&](int key) {
        window.getPeer()->handleKeyPress(juce::KeyPress{key, {}, 0});
        test::deliverMessages(); // Without settle(), because the question goes away by itself after a while.
    };
    const auto click = [&](juce::int64 time) {
        window.click(remove, time);
        test::deliverMessages();
        REQUIRE(test::nameOf(remove) == test::reallyDelete("A"));
    };
    const auto start = juce::Time::currentTimeMillis();
    bool deletes = false;
    SUBCASE("Return after a click on Delete")
    {
        click(start);
        type(juce::KeyPress::returnKey);
    }
    SUBCASE("Escape after a click on Delete")
    {
        click(start);
        type(juce::KeyPress::escapeKey);
    }
    SUBCASE("Return twice, or held down")
    {
        remove.grabKeyboardFocus();
        for (int times = 0; times < 5; ++times)
            type(juce::KeyPress::returnKey);
    }
    SUBCASE("two clicks")
    {
        click(start);
        test::letTimeGoBy(600);
        window.click(remove, start + 1000);
        deletes = true;
    }
    SUBCASE("the keys alone")
    {
        remove.grabKeyboardFocus();
        type(juce::KeyPress::returnKey);
        REQUIRE(test::nameOf(remove) == test::reallyDelete("A"));
        test::letTimeGoBy(600);
        type(juce::KeyPress::tabKey);
        REQUIRE(remove.hasKeyboardFocus(false));
        type(juce::KeyPress::returnKey);
        deletes = true;
    }
    rig.settle();
    CHECK(rig.ownNames() == (deletes ? "B" : "A B"));
}

TEST_CASE("a double click on Delete keeps the sound, and the button still asks")
{
    TwoOwnSounds rig;
    test::HiddenWindow window{*rig.page};
    auto& remove = test::buttonNamed(*rig.page, "Delete");
    window.click(remove, 1000);
    window.click(remove, 1100);
    rig.settle();
    CHECK(rig.ownNames() == "A B");
    CHECK(test::nameOf(remove) == test::reallyDelete("A"));
}

TEST_CASE("fast clicks on Delete never delete an own sound, however many they are")
{
    struct Run {
        int clicks, pause, doubleClick;
    };
    // After the first click of a run, a click would count if those that come too early did not start the wait again.
    for (const auto& run : {Run{8, 150, 1000}, Run{6, 250, 1000}, Run{4, 400, 1000}, Run{2, 600, 1000}}) {
        CAPTURE(run.pause);
        const test::DoubleClickTime time{run.doubleClick};
        test::PressClock clock;
        TwoOwnSounds rig;
        test::HiddenWindow window{*rig.page};
        auto& remove = test::buttonNamed(*rig.page, "Delete");
        for (int number = 0; number < run.clicks; ++number) {
            clock.wait(number == 0 ? 0 : run.pause);
            window.click(remove, 1000 + number * run.pause);
        }
        rig.settle();
        CHECK(rig.ownNames() == "A B");
        CHECK(test::nameOf(remove) == test::reallyDelete("A"));
    }
}

TEST_CASE("a screen reader that presses Delete twice, no faster than a slow double click, keeps the sound")
{
    const test::DoubleClickTime time{1000};
    test::PressClock clock;
    TwoOwnSounds rig;
    test::HiddenWindow window{*rig.page};
    auto& remove = test::buttonNamed(*rig.page, "Delete");
    const auto press = [&] {
        const auto handler = static_cast<juce::Component&>(remove).createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
        test::deliverMessages();
    };
    press();
    REQUIRE(test::nameOf(remove) == test::reallyDelete("A"));
    clock.wait(600);
    press();
    CHECK(rig.ownNames() == "A B");
    clock.wait(1100);
    press();
    rig.settle();
    CHECK(rig.ownNames() == "B");
}

TEST_CASE("a click on the place of Rename while Really delete? is there deletes nothing, and the question stays")
{
    TwoOwnSounds rig;
    test::HiddenWindow window{*rig.page};
    const auto placeOf = [&](juce::Button& button) { return window.getLocalArea(&button, button.getLocalBounds()); };
    const auto placeOfRename = placeOf(test::buttonNamed(*rig.page, "Rename"));
    auto& remove = test::buttonNamed(*rig.page, "Delete");
    window.click(remove, 1000);
    test::deliverMessages();
    REQUIRE(test::nameOf(remove) == test::reallyDelete("A"));
    CHECK_FALSE(placeOf(remove).intersects(placeOfRename));

    test::letTimeGoBy(600);
    window.click(window, 2000, placeOfRename.getCentre() - window.getLocalBounds().getCentre());
    test::deliverMessages();
    CHECK(rig.ownNames() == "A B");
    CHECK_FALSE(rig.isNaming());
    CHECK(test::nameOf(remove) == test::reallyDelete("A"));

    window.click(remove, 3000);
    rig.settle();
    CHECK(rig.ownNames() == "B");
}

TEST_CASE("a press on Really delete? that began too early deletes nothing, however long it is held")
{
    TwoOwnSounds rig;
    test::HiddenWindow window{*rig.page};
    auto& remove = test::buttonNamed(*rig.page, "Delete");
    window.click(remove, 1000);
    REQUIRE(test::nameOf(remove) == test::reallyDelete("A"));
    window.press(remove, 1100);
    test::letTimeGoBy(600);
    window.release(remove, 1200);
    test::deliverMessages();
    rig.settle();
    CHECK(rig.ownNames() == "A B");
    CHECK(test::nameOf(remove) == test::reallyDelete("A"));
}

TEST_CASE("a click on Really delete? more than half a second after asking deletes")
{
    TwoOwnSounds rig;
    test::HiddenWindow window{*rig.page};
    auto& remove = test::buttonNamed(*rig.page, "Delete");
    window.click(remove, 1000);
    REQUIRE(test::nameOf(remove) == test::reallyDelete("A"));
    test::letTimeGoBy(600);
    window.click(remove, 2000);
    rig.settle();
    CHECK(rig.ownNames() == "B");
}

TEST_CASE("two quick presses by a screen reader on Delete keep the sound, and a later one deletes")
{
    TwoOwnSounds rig;
    auto& remove = test::buttonNamed(*rig.page, "Delete");
    const auto pressByScreenReader = [&] {
        auto handler = static_cast<juce::Component&>(remove).createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
        test::deliverMessages();
    };
    pressByScreenReader();
    REQUIRE(test::nameOf(remove) == test::reallyDelete("A"));
    pressByScreenReader();
    rig.settle();
    CHECK(rig.ownNames() == "A B");
    CHECK(test::nameOf(remove) == test::reallyDelete("A"));

    test::letTimeGoBy(600);
    pressByScreenReader();
    rig.settle();
    CHECK(rig.ownNames() == "B");
}

TEST_CASE("Return while the mouse is held on Delete keeps the sound")
{
    int heldAfterwards = 0;
    SUBCASE("for a short time") {}
    SUBCASE("for a long time")
    {
        heldAfterwards = 600;
    }
    TwoOwnSounds rig;
    test::HiddenWindow window{*rig.page};
    auto& remove = test::buttonNamed(*rig.page, "Delete");
    remove.grabKeyboardFocus();
    window.press(remove, 1000);
    REQUIRE(remove.isDown());
    window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey, {}, 0});
    test::deliverMessages();
    REQUIRE(test::nameOf(remove) == test::reallyDelete("A"));
    test::letTimeGoBy(heldAfterwards);
    window.press(remove, 1100 + heldAfterwards, {1, 0}); // A hand is never quite still.
    window.release(remove, 1200 + heldAfterwards, {1, 0});
    test::deliverMessages();
    rig.settle();
    CHECK(rig.ownNames() == "A B");
    CHECK(test::nameOf(remove) == test::reallyDelete("A"));
}

TEST_CASE("Really delete? has a warning on it, and Delete before it has none")
{
    TwoOwnSounds rig;
    const auto points = [&](const juce::String& name) {
        return test::pointsUnlikeUsual(dynamic_cast<juce::TextButton&>(test::buttonNamed(*rig.page, name)));
    };
    CHECK(points("Delete") == 0);
    test::press(*rig.page, "Delete");
    CHECK(points(test::reallyDelete("A")) > 100);
    CHECK(points("Rename") == 0);
    CHECK(points("Edit") == 0);
    test::press(*rig.page, "B"); // Takes the question back.
    rig.settle();
    CHECK(points("Delete") == 0);
}

TEST_CASE("Return keeps a sound under a new name")
{
    TwoOwnSounds rig;
    rig.pressSaveAs();
    rig.nameField().setText("C");
    rig.nameField().keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
    rig.settle();
    CHECK(rig.ownNames() == "A B C");
    CHECK_FALSE(rig.isNaming());
}

TEST_CASE("only Replace has a warning on it, and nobody has to see its colour")
{
    TwoOwnSounds rig;
    auto& title = rig.page->titleRow();
    const auto points = [&](const juce::String& name) {
        rig.settle();
        return test::pointsUnlikeUsual(dynamic_cast<juce::TextButton&>(test::buttonNamed(title, name)));
    };
    rig.saveAsUpToReplace("A");
    CHECK(points("Replace") > 100);
    CHECK(points("Cancel") == 0);
    rig.nameField().setText("C");
    CHECK(points("Save") == 0);
    rig.nameField().setText("B");
    CHECK(points("Replace") > 100);
    test::press(title, "Cancel");
    test::press(*rig.page, "Rename");
    CHECK(points("Rename") == 0);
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

TEST_CASE("the list stays open for a new instrument until the person is done with it")
{
    SynthRig rig;
    rig.openPage(SynthPage::Shows::controls);
    auto& title = rig.page->titleRow();
    const auto isListShown = [&] {
        rig.settle();
        return test::find<SoundList>(*rig.page, "Sounds").isVisible();
    };
    CHECK_FALSE(isListShown());
    test::press(title, "Next instrument"); // The empty slot.
    CHECK(isListShown());

    SUBCASE("which Edit says")
    {
        test::press(*rig.page, "Thud");
        CHECK(isListShown());
        test::press(*rig.page, "Low");
        CHECK(isListShown());
        CHECK(rig.app.editor.song().instruments.size() == 2);
        CHECK(rig.app.editor.song().instruments[1] == test::smallPresets()[1].sound);
        test::press(*rig.page, "Edit");
    }
    SUBCASE("or going to another instrument")
    {
        test::press(*rig.page, "Thud");
        CHECK(isListShown());
        test::press(title, "Previous instrument");
    }
    SUBCASE("or going back without a choice")
    {
        test::press(title, "Previous instrument");
    }
    CHECK_FALSE(isListShown());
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

TEST_CASE("save as right after an undo that takes the copy away works on the instrument left")
{
    SynthRig rig;
    REQUIRE(rig.own.save({{.name = "Mine", .isDrum = false, .controls = {{"tune", 5.0}}}}).ok());
    rig.openPage(SynthPage::Shows::sounds);
    rig.pressInList("Mine");
    rig.settle();
    test::press(rig.page->titleRow(), "Copy");
    rig.app.workspace.undo();
    rig.pressSaveAs();
    CHECK(rig.app.workspace.instrument() == InstrumentNumber{1});
    auto& name = test::find<juce::TextEditor>(rig.page->titleRow(), "Name of the sound");
    CHECK(name.getParentComponent()->isVisible());
    CHECK(name.getText() == "Mine 2");
    name.setText("Saved again");
    rig.settle();
    test::press(rig.page->titleRow(), "Save");
    rig.settle();
    CHECK(rig.app.editor.song().instruments.size() == 1);
    CHECK(rig.sound().name == "Saved again");
    REQUIRE(rig.instrument.preset());
    CHECK(rig.instrument.preset()->isOwn());
}

TEST_CASE("rename right after an undo that takes the copy away works on the instrument left")
{
    SynthRig rig;
    REQUIRE(rig.own.save({{.name = "Mine", .isDrum = false, .controls = {}}}).ok());
    rig.openPage(SynthPage::Shows::sounds);
    rig.pressInList("Mine");
    rig.settle();
    test::press(rig.page->titleRow(), "Copy");
    auto& field = test::find<juce::TextEditor>(rig.page->titleRow(), "Name of the sound");
    const auto isNaming = [&] { return field.getParentComponent()->isVisible(); };

    SUBCASE("when it has a sound of the person's own")
    {
        rig.app.workspace.undo();
        test::press(*rig.page, "Rename");
        CHECK(rig.app.workspace.instrument() == InstrumentNumber{1});
        REQUIRE(isNaming());
        CHECK(field.getText() == "Mine");
        field.setText("Renamed");
        rig.settle();
        test::press(rig.page->titleRow(), "Rename");
        rig.settle();
        CHECK(rig.app.editor.song().instruments.size() == 1);
        CHECK(rig.sound().name == "Renamed");
        CHECK(rig.own.all().size() == 1);
        CHECK(rig.own.all()[0].sound.name == "Renamed");
    }
    SUBCASE("when it has none")
    {
        rig.app.workspace.undo();
        rig.app.workspace.undo();
        test::press(*rig.page, "Rename");
        CHECK(rig.app.workspace.instrument() == InstrumentNumber{1});
        CHECK_FALSE(isNaming());
        CHECK(rig.own.all().size() == 1);
        CHECK(rig.own.all()[0].sound.name == "Mine");
    }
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

TEST_CASE("a sound that replaces the open one ends the input that began on the old one")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("tune");
    const auto& low = test::smallPresets()[1].sound;
    const auto& plain = test::smallPresets()[0].sound;

    SUBCASE("a drag after the page caught up")
    {
        Pointer pointer{*tile};
        pointer.press();
        rig.instrument.load(low);
        rig.settle();
        pointer.releaseAfter(0, -10);
        CHECK(rig.sound() == low);
        CHECK(rig.valueOf("tune") == -12);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.sound() == plain);
        CHECK(rig.valueOf("tune") == 0);
    }
    SUBCASE("a drag released before the page caught up")
    {
        Pointer pointer{*tile};
        pointer.press();
        rig.instrument.load(low);
        pointer.releaseAfter(0, -10);
        rig.settle();
        CHECK(rig.sound() == low);
        CHECK(rig.valueOf("tune") == -12);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.sound() == plain);
        CHECK(rig.valueOf("tune") == 0);
    }
    SUBCASE("a tap waiting for its timer")
    {
        Pointer{*tile}.tap();
        rig.instrument.load(low);
        test::letTimeGoBy(400);
        rig.settle();
        CHECK_FALSE(tile->isTyping());
        CHECK(rig.sound() == low);
        CHECK(rig.valueOf("tune") == -12);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.sound() == plain);
    }
    SUBCASE("a number being typed")
    {
        CHECK(tile->keyPressed(juce::KeyPress{'5', {}, '5'}));
        REQUIRE(tile->isTyping());
        auto& editor = test::find<juce::TextEditor>(*tile, tile->getTitle());
        rig.instrument.load(low);
        editor.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK_FALSE(tile->isTyping());
        CHECK(rig.sound() == low);
        CHECK(rig.valueOf("tune") == -12);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.sound() == plain);
    }
}

TEST_CASE("ordinary drags, taps and typed numbers still work")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("tune");

    SUBCASE("a drag is one undo step")
    {
        Pointer pointer{*tile};
        pointer.press();
        for (int movement = 0; movement < 4; ++movement) {
            pointer.moveBy(0, -15);
            rig.settle();
        }
        pointer.release();
        CHECK(rig.valueOf("tune") == 12);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.valueOf("tune") == 0);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
    SUBCASE("a tap types")
    {
        Pointer{*tile}.tap();
        CHECK(test::fieldOpens(*tile));
    }
    SUBCASE("a typed number changes the value")
    {
        tile->startTyping("5");
        auto& editor = test::find<juce::TextEditor>(*tile, tile->getTitle());
        editor.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK(rig.valueOf("tune") == 5);
    }
    SUBCASE("a typed number counts without Return when the list of sounds opens")
    {
        tile->startTyping("5");
        rig.page->show(SynthPage::Shows::sounds);
        CHECK_FALSE(tile->isTyping());
        CHECK(rig.valueOf("tune") == 5);
    }
    SUBCASE("a typed number counts without Return when the control is pressed again")
    {
        tile->startTyping("5");
        Pointer{*tile}.press();
        CHECK_FALSE(tile->isTyping());
        CHECK(rig.valueOf("tune") == 5);
    }
    SUBCASE("Escape throws a typed number away")
    {
        tile->startTyping("5");
        test::find<juce::TextEditor>(*tile, tile->getTitle()).keyPressed(juce::KeyPress{juce::KeyPress::escapeKey});
        rig.settle();
        CHECK_FALSE(tile->isTyping());
        CHECK(rig.valueOf("tune") == 0);
    }
}

namespace {
const Instrument& soundNamed(std::string_view name)
{
    const auto& all = builtInPresets();
    const auto found = std::ranges::find(all, name, [](const Preset& preset) { return preset.sound.name; });
    REQUIRE(found != all.end());
    return found->sound;
}

struct ButtonRig : SynthRig {
    ButtonRig() : SynthRig(controlTable(), builtInPresets())
    {
        instrument.load(soundNamed("Slide Lead"));
        openPage();
        settle();
    }

    juce::Button& button(const juce::String& name) { return test::buttonNamed(*page, name); }
    juce::ToggleButton& drum() { return dynamic_cast<juce::ToggleButton&>(inTitle("Drum")); }
    void chooseNextSound() { test::press(page->titleRow(), "Next sound"); }
};

void pressWithFinger(juce::Component& button)
{
    Pointer pointer{button};
    pointer.press();
}

void releaseClick(juce::Button& button)
{
    button.triggerClick();
    test::deliverMessages();
}
} // namespace

TEST_CASE("a button released after another sound replaced the one it was pressed on does nothing")
{
    const auto slideLead = soundNamed("Slide Lead");
    const auto roundBass = soundNamed("Round Bass");
    const auto fresh = soundNamed("New Sound");
    ButtonRig rig; // One is enough, because every case runs this function again. Ten would need 1 MB of stack.

    const auto checkReplacementStands = [&] {
        CHECK(rig.sound() == roundBass);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.sound() == slideLead);
        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.sound() == fresh);
        CHECK_FALSE(rig.app.editor.canUndo());
    };

    SUBCASE("Wave Sine")
    {
        SUBCASE("after the page refreshed")
        {
            auto& button = rig.button("Wave Sine");
            pressWithFinger(button);
            rig.chooseNextSound();
            rig.settle();
            releaseClick(button);
            CHECK_FALSE(button.getToggleState());
            CHECK(rig.button("Wave Stair Triangle").getToggleState());
            checkReplacementStands();
        }
        SUBCASE("before the page refreshed")
        {
            auto& button = rig.button("Wave Sine");
            pressWithFinger(button);
            rig.chooseNextSound();
            releaseClick(button);
            CHECK_FALSE(button.getToggleState());
            CHECK(rig.button("Wave Stair Triangle").getToggleState());
            checkReplacementStands();
        }
        SUBCASE("after an undo brought the sound back during the press")
        {
            auto& button = rig.button("Wave Sine");
            pressWithFinger(button);
            rig.chooseNextSound();
            rig.settle();
            rig.app.workspace.undo();
            rig.settle();
            releaseClick(button);
            auto expected = slideLead;
            expected.controls["waveform"] = "sine";
            CHECK(rig.sound() == expected);
            CHECK(button.getToggleState());
        }
    }

    SUBCASE("Drum")
    {
        SUBCASE("after the page refreshed")
        {
            auto& drum = rig.drum();
            pressWithFinger(drum);
            rig.chooseNextSound();
            rig.settle();
            releaseClick(drum);
            CHECK_FALSE(drum.getToggleState());
            checkReplacementStands();
        }
        SUBCASE("before the page refreshed")
        {
            auto& drum = rig.drum();
            pressWithFinger(drum);
            rig.chooseNextSound();
            releaseClick(drum);
            CHECK_FALSE(drum.getToggleState());
            checkReplacementStands();
        }
        SUBCASE("when the new sound is a drum and the page refreshed")
        {
            auto& drum = rig.drum();
            pressWithFinger(drum);
            rig.instrument.load(soundNamed("Kick"));
            rig.settle();
            releaseClick(drum);
            CHECK(drum.getToggleState());
            CHECK(rig.sound() == soundNamed("Kick"));
        }
        SUBCASE("after an undo brought the sound back during the press")
        {
            auto& drum = rig.drum();
            pressWithFinger(drum);
            rig.chooseNextSound();
            rig.settle();
            rig.app.workspace.undo();
            rig.settle();
            releaseClick(drum);
            auto expected = slideLead;
            expected.isDrum = true;
            CHECK(rig.sound() == expected);
            CHECK(drum.getToggleState());
        }
    }
}

TEST_CASE("a button that is held while another sound comes does nothing when it is let go")
{
    for (const auto* name : {"Wave Sine", "Drum", "Arp"})
        for (const auto changesInBetween : {false, true}) {
            CAPTURE(name);
            CAPTURE(changesInBetween);
            ButtonRig rig;
            const auto isInTitle = juce::String{name} != "Wave Sine";
            auto& button = isInTitle ? rig.inTitle(name) : rig.button(name);
            test::HiddenWindow window{isInTitle ? rig.page->titleRow() : *rig.page};
            window.press(button, 1'000'000);
            if (changesInBetween)
                rig.chooseNextSound();
            window.release(button, 1'001'000);
            rig.settle();
            CHECK((rig.sound() == soundNamed("Round Bass")) == changesInBetween);
            CHECK(rig.sound() != soundNamed("Slide Lead"));
        }
}

TEST_CASE("ordinary button presses and the arrow keys still change the sound")
{
    const auto slideLead = soundNamed("Slide Lead");

    SUBCASE("a normal press of Wave Sine")
    {
        ButtonRig rig;
        auto& button = rig.button("Wave Sine");
        pressWithFinger(button);
        releaseClick(button);
        auto expected = slideLead;
        expected.controls["waveform"] = "sine";
        CHECK(rig.sound() == expected);
        CHECK(button.getToggleState());
    }
    SUBCASE("a normal press of Drum")
    {
        ButtonRig rig;
        auto& drum = rig.drum();
        pressWithFinger(drum);
        releaseClick(drum);
        auto expected = slideLead;
        expected.isDrum = true;
        CHECK(rig.sound() == expected);
        CHECK(drum.getToggleState());
    }
    SUBCASE("Wave Sine pressed with no mouse down")
    {
        ButtonRig rig;
        auto& button = rig.button("Wave Sine");
        releaseClick(button);
        auto expected = slideLead;
        expected.controls["waveform"] = "sine";
        CHECK(rig.sound() == expected);
        CHECK(button.getToggleState());
    }
    SUBCASE("Drum pressed with no mouse down")
    {
        ButtonRig rig;
        auto& drum = rig.drum();
        releaseClick(drum);
        auto expected = slideLead;
        expected.isDrum = true;
        CHECK(rig.sound() == expected);
        CHECK(drum.getToggleState());
    }
    SUBCASE("the arrow keys on the waves")
    {
        ButtonRig rig;
        const auto& wave = controlInfo(Control::waveform);
        const auto next = toStore(wave, rig.instrument.value(wave) + 1);
        CHECK(rig.choices("waveform")->keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
        auto expected = slideLead;
        expected.controls["waveform"] = next;
        CHECK(rig.sound() == expected);
    }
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
    press("Instrument Edit");
    auto& page = test::find<SynthPage>(view, "Edit instrument");
    test::press(page, "Edit");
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
    press("Piano");
    press("Instrument Edit");
    press("Piano");
}

// Draws the page with a drum, a bass, a sound of three oscillators and an arpeggiator when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_synth_tests -tc="pictures*"
TEST_CASE("pictures of the page")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;

    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    const std::array sounds{std::pair{"Kick", "Kick"}, std::pair{"Bass", "Buzz Bass"},
                            std::pair{"Pad", "Major Pad"}, std::pair{"Arp", "Arcade Major"}};
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        test::Rig rig;
        REQUIRE(rig.app.workspace.openSong(makeNewSong()));
        PageView view{rig.model};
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
        test::press(view, "Instrument Edit");
        for (const auto& [family, sound] : sounds) {
            switchView();
            test::press(view, "Factory folder " + juce::String{family});
            test::press(view, sound);
            if (juce::String{family} == "Kick")
                save("list");
            switchView();
            save(sound);
            if (juce::String{family} == "Pad") {
                test::press(view, "Oscillator 1 solo");
                save("solo");
            }
        }
        test::press(view, "Save as");
        test::press(view, "Custom 1");
        save("naming");
        auto& title = test::find<SynthPage>(view, "Edit instrument").titleRow();
        test::press(title, "Save");
        test::press(title, "Save as");
        auto& name = test::find<juce::TextEditor>(title, "Name of the sound");
        const auto taken = name.getText();
        test::press(view, "Custom 1");
        name.setText(taken);
        save("naming-taken");
        test::press(title, "Cancel");
        switchView();
        save("list-own");
        test::press(test::find<SynthPage>(view, "Edit instrument"), "Delete");
        save("list-really-delete");
        switchView();
        test::press(title, "Save as");
        test::find<juce::TextEditor>(title, "Name of the sound").setText("Warm brass with a slow filter and echoes");
        test::press(title, "Save");
        save("long-name");
    }
}

TEST_CASE("Sound opens and closes the picker at the empty instrument slot")
{
    test::Rig rig;
    REQUIRE(rig.app.workspace.openSong(makeNewSong()));
    PageView view{rig.model};
    const auto count = rig.app.editor.song().instruments.size();
    for (size_t i = 0; i < count; ++i) {
        test::press(view, "Next instrument");
        test::deliverMessages();
    }
    auto& sound = test::find(view, "Instrument Edit");
    REQUIRE(sound.isEnabled());
    test::press(view, "Instrument Edit");
    test::deliverMessages();
    REQUIRE(test::find<SoundList>(view, "Sounds").isVisible());
    test::press(view, "Instrument Edit");
    test::deliverMessages();
    CHECK_FALSE(sound.getToggleState());
    CHECK(rig.app.editor.song().instruments.size() == count);
}
