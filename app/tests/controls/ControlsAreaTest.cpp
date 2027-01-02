#include "../ButtonLook.h"
#include "../HiddenWindow.h"
#include "Checks.h"
#include "KeyboardRig.h"

#include "controls/ControlsArea.h"
#include "controls/ValueSlider.h"
#include "core/edit/TrackLockCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct ControlsRig : Rig {
    ControlsRig()
    {
        area.setSize(912, 104); // Standalone, before PageView shares the edit buttons.
    }

    void press(const juce::String& title)
    {
        click(area, title);
        deliverChanges();
    }

    bool canPress(const juce::String& title) { return find(area, title).isEnabled(); }
    bool isLit(const juce::String& title) { return find(area, title).getToggleState(); }

    /// Types into the number beside a slider, as a person would.
    void type(const juce::String& name, const juce::String& text)
    {
        find<juce::Label>(area, name + " number").setText(text, juce::sendNotificationSync);
        deliverChanges();
    }

    void takeHoldOf(const juce::String& name) { find<juce::Slider>(area, name).onDragStart(); }
    void drag(const juce::String& name, std::initializer_list<int> values)
    {
        for (const int value : values)
            find<juce::Slider>(area, name).setValue(value, juce::sendNotificationSync);
        deliverChanges();
    }
    void letGoOf(const juce::String& name) { find<juce::Slider>(area, name).onDragEnd(); }

    juce::String shown(const juce::String& name) { return find<juce::Label>(area, name + " number").getText(); }

    const Song& song() const { return app.editor.song(); }

    ControlsArea area{app};
};

} // namespace

TEST_CASE("the controls are named, explained, large enough to tap and do not overlap")
{
    ControlsRig rig;
    checkButtons(rig.area);
}

TEST_CASE("the controls stand in two rows, in their order, with room between their groups")
{
    ControlsRig rig;
    const auto placeOf = [&rig](const char* title) { // A slider stands in a box with its label and its number.
        const auto* part = &find<juce::Component>(rig.area, title);
        while (part->getParentComponent() != &rig.area)
            part = part->getParentComponent();
        return part->getBounds();
    };
    const auto checkRow = [&](std::initializer_list<const char*> titles) {
        const auto top = placeOf(*titles.begin()).getY();
        int end = 0;
        for (const auto* title : titles) {
            INFO(title);
            const auto place = placeOf(title);
            CHECK(place.getX() > end);
            if (juce::String(title) != "Mixer")
                CHECK(place.getY() == top);
            end = place.getRight();
        }
    };
    checkRow({"Select all", "Dragging moves notes and patterns", "Velocity", "Glide",
              "Automation", "Mixer"});
    checkRow({"Cut", "Copy", "Paste", "Options", "Shuffle %", "Slower", "Faster", "Tempo", "Mixer"});
    CHECK(placeOf("Cut").getY() >= placeOf("Glide").getBottom());

    const auto between = [&](const char* left, const char* right) {
        return placeOf(left).withLeft(placeOf(left).getRight()).withRight(placeOf(right).getX());
    };

    CHECK(placeOf("Cut").getX() == look::size::gap);

    CHECK(placeOf("Dragging moves notes and patterns").getRight() == placeOf("Options").getRight());
    CHECK(between("Options", "Shuffle %").getWidth() >= look::size::gap);
    CHECK(between("Shuffle %", "Slower").getWidth() >= look::size::gap);
    CHECK(between("Faster", "Tempo").getWidth() >= look::size::gap);
    CHECK(between("Tempo", "Mixer").getWidth() >= look::size::gap);
}

TEST_CASE("tempo stays between 40 and 280, however it is changed")
{
    ControlsRig rig;
    CHECK(rig.shown("Tempo") == "120");
    rig.press("Faster");
    CHECK(rig.song().tempo == Tempo(121));
    rig.press("Slower");
    CHECK(rig.song().tempo == Tempo(120));

    rig.type("Tempo", "300");
    CHECK(rig.song().tempo == Tempo(280));
    CHECK(rig.shown("Tempo") == "280");
    CHECK_FALSE(rig.canPress("Faster"));
    rig.type("Tempo", "7");
    CHECK(rig.song().tempo == Tempo(40));
    CHECK_FALSE(rig.canPress("Slower"));

    for (const auto* nonsense : {"", "fast", "-90"}) {
        rig.type("Tempo", nonsense);
        CHECK(rig.song().tempo == Tempo(40));
        CHECK(rig.shown("Tempo") == "40");
    }
}

TEST_CASE("shuffle stays between 0 and 100")
{
    ControlsRig rig;
    CHECK(rig.shown("Shuffle %") == "0");
    rig.type("Shuffle %", "67");
    CHECK(rig.song().shuffle == Shuffle(67));
    rig.type("Shuffle %", "101");
    CHECK(rig.song().shuffle == Shuffle(100));
    rig.type("Shuffle %", "0");
    CHECK(rig.song().shuffle == Shuffle(0));
}

TEST_CASE("one drag of a slider is one undo step")
{
    ControlsRig rig;
    rig.takeHoldOf("Tempo");
    rig.drag("Tempo", {130, 150, 170});
    rig.letGoOf("Tempo");
    CHECK(rig.song().tempo == Tempo(170));
    rig.app.workspace.undo();
    CHECK(rig.song().tempo == Tempo(120));
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("an edit from elsewhere while a slider is held is an undo step of its own")
{
    ControlsRig rig;
    rig.takeHoldOf("Tempo");
    rig.drag("Tempo", {130, 150});
    rig.app.workspace.enterNote(Pitch(60));
    rig.drag("Tempo", {160, 170});
    rig.letGoOf("Tempo");

    rig.app.workspace.undo();
    CHECK(rig.song().tempo == Tempo(150));
    CHECK(rig.noteAt(0, 0));
    rig.app.workspace.undo();
    CHECK(rig.song().tempo == Tempo(150));
    CHECK_FALSE(rig.noteAt(0, 0));
    rig.app.workspace.undo();
    CHECK(rig.song().tempo == Tempo(120));
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("two sliders held at once, and undo during a drag, keep their steps apart")
{
    ControlsRig rig;
    rig.takeHoldOf("Tempo");
    rig.takeHoldOf("Shuffle %");
    rig.drag("Tempo", {130});
    rig.drag("Shuffle %", {20, 40});
    rig.letGoOf("Tempo");
    rig.drag("Shuffle %", {60});
    rig.app.workspace.undo();
    CHECK(rig.song().shuffle == Shuffle(0));
    CHECK(rig.song().tempo == Tempo(130));
    rig.deliverChanges();

    rig.drag("Shuffle %", {70, 80});
    rig.letGoOf("Shuffle %");
    rig.app.workspace.enterStop();
    rig.app.workspace.undo();
    CHECK(rig.song().shuffle == Shuffle(80));
    rig.app.workspace.undo();
    CHECK(rig.song().shuffle == Shuffle(0));
    CHECK(rig.song().tempo == Tempo(130));
}

TEST_CASE("the velocity number follows the tapped note and changes it, from 1 to 127")
{
    ControlsRig rig;
    CHECK(rig.shown("Velocity") == "127");
    rig.put(0, 2, noteWith(60, 33));
    rig.app.workspace.tapSlot({0, 2});
    CHECK(rig.shown("Velocity") == "33");
    rig.type("Velocity", "0");
    CHECK(rig.noteAt(0, 2)->velocity == Velocity(1));
    rig.type("Velocity", "200");
    CHECK(rig.noteAt(0, 2)->velocity == Velocity(127));
}

TEST_CASE("the selection and clipboard buttons do their jobs")
{
    ControlsRig rig;
    rig.put(0, 0, noteWith(60));
    CHECK_FALSE(rig.canPress("Paste"));
    rig.press("Copy");
    CHECK(rig.noteAt(0, 0));
    CHECK(rig.canPress("Paste"));
    rig.press("Select all");
    CHECK(rig.app.workspace.selection() == SlotRect::wholeGrid());
    rig.press("Cut");
    CHECK_FALSE(rig.noteAt(0, 0));
    if (!rig.coreCan(pasteSlots(0, {0, 0}, {.tracks = 1, .steps = 1, .slots = {Empty{}}})))
        return;
    rig.press("Paste");
    CHECK(rig.noteAt(0, 0));
}

TEST_CASE("one button switches dragging between move and copy")
{
    ControlsRig rig;
    auto& button = find(rig.area, "Dragging moves notes and patterns");
    CHECK(button.getButtonText() == "Drag: Move");
    rig.press("Dragging moves notes and patterns");
    CHECK(rig.app.workspace.dragAction() == DragAction::copy);
    CHECK(button.getButtonText() == "Drag: Copy");
    checkButtons(rig.area); // The longer word fits as well.
    rig.press("Dragging copies notes and patterns");
    CHECK(rig.app.workspace.dragAction() == DragAction::move);
}

TEST_CASE("while a finger holds the grid, buttons that edit or select do nothing")
{
    ControlsRig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60, 90));
    workspace.tapSlot({0, 0});
    workspace.copy();
    workspace.select(SlotRect::spanning({0, 0}, {0, 3}));
    rig.deliverChanges();
    const Song before = rig.song();
    const SlotRect selected = workspace.selection();

    workspace.setDragging(true);
    for (const auto* title : {"Glide", "Cut", "Copy", "Paste", "Select all"}) {
        INFO(title);
        rig.press(title);
        CHECK(rig.song() == before);
        CHECK(workspace.selection() == selected);
    }
    rig.type("Velocity", "10");
    CHECK(rig.song() == before);
    CHECK(rig.shown("Velocity") == "90");
    workspace.letGo(workspace.pressKey(Pitch(72)));
    CHECK(rig.song() == before);

    workspace.setDragging(false);
    rig.press("Cut");
    CHECK_FALSE(rig.noteAt(0, 0));
}

TEST_CASE("while Clone or Select waits, the controls that edit or select are grey")
{
    for (const auto press : {&Workspace::pressClone, &Workspace::pressSelect}) {
        ControlsRig rig;
        Workspace& workspace = rig.app.workspace;
        rig.put(0, 0, noteWith(60, 90));
        workspace.select(SlotRect::single({0, 0}));
        workspace.copy();
        rig.deliverChanges();
        const Song before = rig.song();
        const std::vector<const char*> edits{"Glide", "Automation",   "Cut",       "Copy",
                                             "Paste", "Select all"};
        const auto checkCanPress = [&](bool canPress) {
            for (const auto* title : edits) {
                CAPTURE(title);
                CHECK(rig.canPress(title) == canPress);
            }
        };

        checkCanPress(true);
        (workspace.*press)();
        CAPTURE(workspace.isCloning());
        checkCanPress(false);
        for (const auto* title : edits)
            find(rig.area, title).onClick();
        rig.deliverChanges();
        checkCanPress(false);
        CHECK(workspace.isHalfDone());
        CHECK(rig.song() == before);
        workspace.cancelHalfDone();
        checkCanPress(true);
    }
}

TEST_CASE("Glide changes the note at the cursor")
{
    ControlsRig rig;
    CHECK_FALSE(rig.canPress("Glide"));
    rig.put(0, 0, noteWith(60));
    rig.app.workspace.select(SlotRect::spanning({0, 0}, {0, 3}));

    if (rig.coreCan(setGlide(0, SlotRect::single({0, 0}), true))) {
        rig.press("Glide");
        CHECK(rig.noteAt(0, 0)->glide);
        CHECK(rig.isLit("Glide"));
        rig.press("Glide");
        CHECK_FALSE(rig.noteAt(0, 0)->glide);
    }
}

namespace {

/// The mouse on a slider, while the song in view changes under it.
struct HeldRig : ControlsRig {
    HeldRig() { open(); }

    static Song songWithNote()
    {
        Song song = songWithFourPatterns();
        song.patterns.at(0).at({0, 0}) = noteWith(60, 33);
        return song;
    }

    void change()
    {
        app.workspace.swapSong(other);
        deliverChanges();
    }
    void open()
    {
        REQUIRE(app.workspace.openSong(songWithNote()).ok());
        app.workspace.tapSlot({0, 0});
        deliverChanges();
    }

    HiddenWindow window{area};
    SongAside other{songWithNote()};
};

} // namespace

TEST_CASE("a hand that still holds a slider changes nothing in another song until its next press")
{
    for (const char* name : {"Tempo", "Shuffle %", "Velocity"}) {
        CAPTURE(name);
        HeldRig rig;
        const auto& slider = find<juce::Slider>(rig.area, name);
        const auto middle = slider.getLocalBounds().getCentre().toFloat();
        const Song before = rig.song();
        rig.window.pressAt(slider, middle, 1000);
        rig.window.dragTo(slider, middle.translated(10, 0), 1100);
        rig.deliverChanges();
        const Song left = rig.song();
        REQUIRE_FALSE(left == before);

        rig.change();
        const Song other = rig.song();
        rig.window.dragTo(slider, middle.translated(20, 0), 1200);
        rig.window.releaseAt(slider, middle.translated(20, 0), 1300);
        rig.deliverChanges();
        CHECK(rig.song() == other);
        CHECK_FALSE(rig.app.editor.canUndo());
        rig.window.clickAt(slider, middle.translated(-30, 0), 3000);
        rig.deliverChanges();
        CHECK_FALSE(rig.song() == other);

        rig.change();
        CHECK(rig.song() == left);
        rig.app.workspace.undo();
        CHECK(rig.song() == before);
    }
}

TEST_CASE("a hand that still holds a slider changes nothing in a song that is opened, until its next press")
{
    for (const char* name : {"Tempo", "Shuffle %", "Velocity"}) {
        CAPTURE(name);
        HeldRig rig;
        const auto& slider = find<juce::Slider>(rig.area, name);
        const auto middle = slider.getLocalBounds().getCentre().toFloat();
        rig.window.pressAt(slider, middle, 1000);
        rig.window.dragTo(slider, middle.translated(10, 0), 1100);
        rig.deliverChanges();
        REQUIRE(rig.app.editor.canUndo());
        rig.open();
        const Song opened = rig.song();
        rig.window.dragTo(slider, middle.translated(20, 0), 1200);
        rig.window.releaseAt(slider, middle.translated(20, 0), 1300);
        rig.deliverChanges();
        CHECK(rig.song() == opened);
        CHECK_FALSE(rig.app.editor.canUndo());

        rig.window.clickAt(slider, middle.translated(-30, 0), 3000);
        rig.deliverChanges();
        CHECK_FALSE(rig.song() == opened);
    }
}

TEST_CASE("a number that is half typed is not meant for another song")
{
    for (const auto& [name, usual] : {std::pair{"Tempo", "120"}, std::pair{"Shuffle %", "0"}}) {
        for (const auto change : {&HeldRig::change, &HeldRig::open}) {
            CAPTURE(name);
            CAPTURE(change == &HeldRig::open);
            HeldRig rig;
            auto& number = find<juce::Label>(rig.area, juce::String(name) + " number");
            number.showEditor();
            REQUIRE(number.isBeingEdited());
            number.getCurrentTextEditor()->setText("97");
            (rig.*change)();
            CHECK_FALSE(number.isBeingEdited());
            number.hideEditor(false); // As a click elsewhere does with a field that is still open.
            rig.deliverChanges();
            CHECK(rig.shown(name) == usual);
            CHECK_FALSE(rig.app.editor.canUndo());
        }
    }
}

TEST_CASE("a button for the tempo that is held stops at another song, and its next press counts again")
{
    HeldRig rig;
    const auto& faster = find(rig.area, "Faster");
    rig.window.press(faster, 1000);
    rig.change();
    rig.waitForTimers(450); // It would repeat by then.
    rig.window.release(faster, 1500);
    rig.deliverChanges();
    CHECK(rig.song().tempo == Tempo{120});
    rig.window.click(faster, 3000);
    rig.deliverChanges();
    CHECK(rig.song().tempo == Tempo{121});
}

TEST_CASE("footer values open one at a time and step by one")
{
    juce::Component bar;
    bar.setSize(1140, 500);
    ValueSliderRow row;
    NumberControl tempo{"Tempo", "Beats per minute", {40, 240, 128}};
    NumberControl shuffle{"Shuffle %", "Delay", {0, 100, 20}};
    bar.addAndMakeVisible(tempo);
    bar.addAndMakeVisible(shuffle);
    std::array<juce::Component, 17> others;
    std::vector<juce::Component*> parts;
    for (auto& button : others) {
        bar.addAndMakeVisible(button);
        parts.push_back(&button);
    }
    parts.insert(parts.begin() + 13, {&tempo, &shuffle});
    row.place({0, 0, 1136, 46}, parts);
    HiddenWindow window{bar};
    const auto closed = tempo.getBounds();
    window.click(tempo, 1000);
    REQUIRE(tempo.getBounds() == closed);
    auto& up = find(window, "Tempo up");
    window.click(up, 1500);
    CHECK(tempo.value() == 129);
    window.click(find(window, "Tempo down"), 2000);
    CHECK(tempo.value() == 128);
    window.press(up, 2200);
    tempo.forgetInput();
    tempo.show(120);
    window.release(up, 2300);
    CHECK(tempo.value() == 120);
    window.click(shuffle, 2500);
    CHECK(find(window, "Shuffle % up").isShowing());
    CHECK(std::abs(tempo.getWidth() - others.front().getWidth()) <= 1);
    window.clickAt(shuffle, {40, 10}, 3000);
    CHECK_FALSE(find(window, "Shuffle % up").isShowing());
}

TEST_CASE("footer drag anchors at the press and restores both sides on release")
{
    for (const int width : {960, 1280}) {
        for (const int count : {15, 19}) {
            CAPTURE(width);
            CAPTURE(count);
            juce::Component page, bar;
            page.setSize(width, 500);
            page.addAndMakeVisible(bar);
            bar.setSize(1280, 54);
            bar.setTransform(juce::AffineTransform::scale(static_cast<float>(width) / 1280));
            ValueSliderRow row;
            NumberControl tempo{"Tempo", "Beats per minute", {40, 280, 160}};
            bar.addAndMakeVisible(tempo);
            std::array<juce::Component, 18> others;
            std::vector<juce::Component*> parts;
            for (int i = 0; i < count - 1; ++i) {
                bar.addAndMakeVisible(others[i]);
                parts.push_back(&others[i]);
            }
            parts.insert(parts.end() - 5, &tempo);
            row.place({6, 4, 1140, 46}, parts);
            HiddenWindow window{page};
            const auto closed = tempo.getBounds();
            const auto press = closed.getCentre().toFloat();
            window.pressAt(bar, press, 1000);
            CHECK(tempo.value() == 160);
            window.dragTo(bar, press.translated(10, 0), 1100);
            REQUIRE(tempo.getBounds() == closed);
            CHECK(std::abs(tempo.value() - 178) <= 2);
            CHECK(tempo.heldSlider() == &tempo);
            CHECK(parts.front()->getX() == 6);
            CHECK(parts.back()->getRight() == 1146);
            for (int i = 1; i < count; ++i)
                CHECK(parts[i]->getX() == parts[i - 1]->getRight() + 4);
            window.dragTo(bar, press.translated(-67, 0), 1200);
            CHECK(tempo.value() <= 42);
            window.dragTo(bar, press.translated(67, 0), 1300);
            CHECK(tempo.value() >= 278);
            window.releaseAt(bar, press.translated(67, 0), 1400);
            CHECK(tempo.getBounds() == closed);
            CHECK(tempo.heldSlider() == nullptr);

            window.click(tempo, 2000);
            REQUIRE(tempo.getBounds() == closed);
            auto& slider = find<juce::Slider>(page, "Tempo");
            REQUIRE(slider.isShowing());
            window.pressAt(slider, {12, static_cast<float>(slider.getHeight() - 2)}, 2500);
            CHECK(tempo.value() <= 42);
            window.dragTo(slider, {12, 2}, 2600);
            CHECK(tempo.value() >= 278);
            window.releaseAt(slider, {12, 2}, 2700);
            CHECK(tempo.getBounds() == closed);
        }
    }
}
