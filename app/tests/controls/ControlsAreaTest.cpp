#include "../ButtonLook.h"
#include "../synth/HiddenWindow.h"
#include "Checks.h"
#include "KeyboardRig.h"

#include "controls/ControlsArea.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct ControlsRig : Rig {
    ControlsRig()
    {
        const auto place = layout::areaBounds().controls;
        area.setSize(place.getWidth(), place.getHeight());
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

TEST_CASE("the controls stand in two rows, in the order and beside the free place that Louie drew")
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
    checkRow({"Back to start", "Play", "Loop", "Undo", "Redo", "Velocity", "Glide", "Tempo", "Volume",
              "Mixer"});
    checkRow({"Cut", "Copy", "Paste", "Shuffle %", "Slower", "Faster", "Select track", "Select all",
              "Dragging moves notes and patterns", "Options", "Mixer"});
    CHECK(placeOf("Cut").getY() >= placeOf("Play").getBottom());

    const auto between = [&](const char* left, const char* right) {
        return placeOf(left).withLeft(placeOf(left).getRight()).withRight(placeOf(right).getX());
    };
    CHECK(between("Loop", "Undo").getWidth() == between("Play", "Loop").getWidth());
    CHECK(between("Undo", "Redo").getWidth() == between("Play", "Loop").getWidth());

    const auto& slider = find<juce::Slider>(rig.area, "Tempo");
    const auto underTempo = rig.area.getLocalArea(&slider, slider.getLocalBounds());
    CHECK(placeOf("Slower").getX() >= underTempo.getX());
    CHECK(placeOf("Faster").getRight() <= underTempo.getRight());

    const auto areas = layout::areaBounds();
    const auto rightOfButtonGrid = areas.buttons.getRight() + look::size::gap - areas.controls.getX();
    CHECK(placeOf("Cut").getX() >= rightOfButtonGrid);

    for (const juce::String part : {"", " number"}) // As large as Velocity, and in its box in the same place.
        CHECK(find<juce::Component>(rig.area, "Volume" + part).getBounds() ==
              find<juce::Component>(rig.area, "Velocity" + part).getBounds());
    CHECK(placeOf("Volume").getX() + areas.controls.getX() == 900);
    CHECK(between("Tempo", "Volume").getWidth() >= look::size::gap);
    CHECK(between("Volume", "Mixer").getWidth() >= look::size::gap);
}

namespace {
// The message over the upper row of controls.
struct MessageRig : ControlsRig {
    void say(const juce::String& newText)
    {
        text = newText;
        app.workspace.say(text);
        REQUIRE(message.isVisible());
        REQUIRE(message.getDescription() == text);
    }

    bool endsAt(const juce::Component& part) const
    {
        CHECK(message.getX() == velocity.getX());
        CHECK(message.getHeight() == velocity.getHeight());
        CHECK_FALSE(message.getBounds().intersects(volume.getBounds()));
        return message.getRight() == part.getRight();
    }

    // As it is painted. A text that is cut has dots in place of its last letters, so it looks the same with another one
    // at the end. A comma is as wide as a full stop.
    bool isWhole()
    {
        REQUIRE(text.endsWithChar('.'));
        const auto whole = text;
        const auto picture = message.createComponentSnapshot(message.getLocalBounds());
        say(whole.dropLastCharacters(1) + ",");
        const auto other = message.createComponentSnapshot(message.getLocalBounds());
        say(whole);
        return !isSame(picture, other, picture.getBounds().toFloat());
    }

    // In one line, with letters as wide as anywhere else.
    bool fitsWithoutSqueezing() const
    {
        return juce::GlyphArrangement::getStringWidth(look::font::body(), text) <=
               static_cast<float>(message.getWidth() - 2 * 12);
    }

    const juce::Component& boxOf(const char* title) { return *find<juce::Slider>(area, title).getParentComponent(); }

    juce::String text;
    juce::Component& message = find<juce::Component>(area, "Message");
    const juce::Component& velocity = boxOf("Velocity");
    const juce::Component& glide = find(area, "Glide");
    const juce::Component& tempo = boxOf("Tempo");
    const juce::Component& volume = boxOf("Volume");
};

const juce::String longName = // 100 letters.
    "Night train to the city by the sea in early December rain, the long version for the band, take three";
} // namespace

TEST_CASE("a short message ends at Glide, and a click reaches Tempo while it is there")
{
    MessageRig rig;
    HiddenWindow window{rig.area};
    for (const char* text : {"Saved Night bus.rib.", "Choose a sound first."}) {
        CAPTURE(text);
        rig.say(text);
        CHECK(rig.endsAt(rig.glide));
        CHECK(rig.isWhole());
    }
    REQUIRE(rig.song().tempo == Tempo{120});
    window.click(find<juce::Slider>(rig.area, "Tempo"), 1000); // In the middle.
    rig.deliverChanges();
    CHECK(rig.song().tempo == Tempo{160});
    rig.type("Tempo", "90");
    CHECK(rig.song().tempo == Tempo{90});
    CHECK(rig.message.isVisible());
}

TEST_CASE("a message that needs more room covers Tempo, too, but never Volume, and is whole")
{
    MessageRig rig;
    for (const juce::String& text :
         {juce::String{"Saved Pond at midnight (new version 2).rib, but not in the Songs folder beside the app. It is "
                       "in C:\\Users\\Someone\\Documents\\Music\\Projects 2026\\Album\\Songs."},
          "Saved " + longName + ".rib.", "Saved " + longName.replaceCharacter(' ', '_') + ".rib.",
          juce::String{"This sound was made with a newer version. Some of it will be missing or sound different."}}) {
        CAPTURE(text);
        rig.say(text);
        CHECK(rig.endsAt(rig.tempo));
        CHECK(rig.isWhole());
    }
}

TEST_CASE("the name of a song decides where the message ends, also right after another message")
{
    MessageRig rig;
    REQUIRE(longName.length() == 100);
    int longestInOneLine = 0;
    for (int length = 1; length <= longName.length(); ++length) {
        CAPTURE(length);
        rig.say("Saved " + longName.substring(0, length) + ".rib.");
        CHECK(rig.isWhole());
        if (rig.endsAt(rig.glide)) {
            CHECK(rig.fitsWithoutSqueezing());
            CHECK(longestInOneLine == length - 1);
            longestInOneLine = length;
        } else {
            CHECK(rig.endsAt(rig.tempo));
        }
    }
    CHECK(longestInOneLine >= 25);
    CHECK(longestInOneLine < 60);
    rig.say("Saved Night bus.rib.");
    CHECK(rig.endsAt(rig.glide));
}

TEST_CASE("a message from before the page has its size, as at the start of the app, stands in its place after that")
{
    // Letters are narrower on Windows than on a Mac. The second text is too long for the short place on both.
    for (const auto& [text, last] :
         {std::pair{"Choose a sound first.", "Glide"},
          std::pair{"This sound was made with a newer version. Some of it will be missing or sound different.",
                    "Tempo"}}) {
        CAPTURE(text);
        Rig rig;
        ControlsArea area{rig.app};
        rig.app.workspace.say(text);
        const auto place = layout::areaBounds().controls;
        area.setSize(place.getWidth(), place.getHeight());
        const auto* lastPart = &find<juce::Component>(area, last);
        while (lastPart->getParentComponent() != &area)
            lastPart = lastPart->getParentComponent();
        const auto& message = find<juce::Component>(area, "Message");
        CHECK(message.isVisible());
        CHECK(message.getX() == find<juce::Slider>(area, "Velocity").getParentComponent()->getX());
        CHECK(message.getRight() == lastPart->getRight());
    }
}

TEST_CASE("Play lights up and turns into Stop")
{
    ControlsRig rig;
    rig.press("Play");
    CHECK(rig.app.workspace.isPlaying());
    auto& stop = find(rig.area, "Stop");
    CHECK(stop.getToggleState());
    CHECK(pointsIn(stop, look::colour::textOnActive) > 100); // The square of Stop has no colour of its own.
    CHECK(pointsIn(stop, look::colour::active) > stop.getWidth() * stop.getHeight() / 2);
    CHECK(edgeOf(stop) == look::colour::outline); // As on every lit button.
    rig.runSteps(3);
    rig.press("Stop");
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK_FALSE(find(rig.area, "Play").getToggleState());
}

TEST_CASE("the triangle and the edge of Play are green, and nothing else on the button has a colour")
{
    ControlsRig rig;
    checkSignAndEdge(find(rig.area, "Play"), look::colour::ribbitGreen, find(rig.area, "Back to start"));
}

TEST_CASE("the ring that shows where the keyboard is takes the place of the green edge of Play")
{
    ControlsRig rig;
    HiddenWindow window{rig.area};
    auto& play = find(rig.area, "Play");
    play.grabKeyboardFocus();
    REQUIRE(play.hasKeyboardFocus(false));
    CHECK(edgeOf(play) == look::colour::focus);
}

TEST_CASE("back to start and loop do their jobs")
{
    ControlsRig rig;
    rig.app.workspace.togglePlay();
    rig.runSteps(3);
    rig.app.workspace.togglePlay();
    REQUIRE(rig.app.workspace.playhead().step != 0);
    rig.press("Back to start");
    CHECK(rig.app.workspace.playhead().step == 0);
    rig.press("Loop");
    CHECK(rig.isLit("Loop"));
    CHECK(rig.app.workspace.isLooping());
    rig.press("Loop");
    CHECK_FALSE(rig.app.workspace.isLooping());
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

TEST_CASE("undo and redo can be pressed only when there is something to bring back")
{
    ControlsRig rig;
    CHECK_FALSE(rig.canPress("Undo"));
    CHECK_FALSE(rig.canPress("Redo"));
    rig.app.workspace.enterStop();
    rig.deliverChanges();
    CHECK(std::holds_alternative<Stop>(rig.at(0, 0)));
    rig.press("Undo");
    CHECK(std::holds_alternative<Empty>(rig.at(0, 0)));
    CHECK_FALSE(rig.canPress("Undo"));
    rig.press("Redo");
    CHECK(std::holds_alternative<Stop>(rig.at(0, 0)));
}

TEST_CASE("the selection and clipboard buttons do their jobs")
{
    ControlsRig rig;
    rig.put(0, 0, noteWith(60));
    CHECK_FALSE(rig.canPress("Paste"));
    rig.press("Select track");
    CHECK(rig.app.workspace.selection() == SlotRect::wholeTrack(0));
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

TEST_CASE("while a finger holds the grid, buttons that edit or select do nothing, and Loop and Play still work")
{
    ControlsRig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60, 90));
    workspace.tapSlot({0, 0});
    workspace.copy();
    workspace.undo();
    workspace.redo();
    rig.put(0, 1, noteWith(62));
    workspace.undo(); // So that Undo and Redo both have something to do.
    workspace.select(SlotRect::spanning({0, 0}, {0, 3}));
    rig.deliverChanges();
    const Song before = rig.song();
    const SlotRect selected = workspace.selection();

    workspace.setDragging(true);
    for (const auto* title : {"Undo", "Redo", "Glide", "Cut", "Copy", "Paste", "Select track", "Select all"}) {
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

    rig.press("Loop");
    CHECK(workspace.isLooping());
    rig.press("Play");
    CHECK(workspace.isPlaying());
    rig.press("Stop");
    CHECK_FALSE(workspace.isPlaying());

    workspace.setDragging(false);
    rig.press("Cut");
    CHECK_FALSE(rig.noteAt(0, 0));
}

TEST_CASE("while Clone or Select waits, the buttons that edit or select are grey, and Loop and Play still work")
{
    for (const auto press : {&Workspace::pressClone, &Workspace::pressSelect}) {
        ControlsRig rig;
        Workspace& workspace = rig.app.workspace;
        rig.put(0, 0, noteWith(60, 90));
        rig.put(0, 1, noteWith(62));
        workspace.undo(); // So that Undo and Redo both have something to do.
        workspace.select(SlotRect::single({0, 0}));
        workspace.copy();
        rig.deliverChanges();
        const Song before = rig.song();
        const std::vector<const char*> edits{"Undo", "Redo",  "Glide",        "Cut",
                                             "Copy", "Paste", "Select track", "Select all"};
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
        rig.press("Loop");
        rig.press("Play");
        rig.deliverChanges();
        checkCanPress(false);
        CHECK(workspace.isLooping());
        CHECK(workspace.isPlaying());
        CHECK(workspace.isHalfDone());
        CHECK(rig.song() == before);
        workspace.cancelHalfDone();
        checkCanPress(true);
    }
}

TEST_CASE("the space bar plays and stops, once for each press")
{
    ControlsRig rig;
    WindowKeys& keys = rig.area.windowKeys();
    bool isHeld = true;
    keys.isKeyDown = [&](int) { return isHeld; };
    const juce::KeyPress space(juce::KeyPress::spaceKey, {}, ' ');
    CHECK(keys.keyPressed(space, nullptr));
    CHECK(keys.keyPressed(space, nullptr)); // The computer repeats a held key.
    CHECK(rig.app.workspace.isPlaying());
    isHeld = false;
    keys.keyStateChanged(false, nullptr);
    CHECK(keys.keyPressed(space, nullptr));
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK_FALSE(keys.keyPressed(juce::KeyPress('a'), nullptr));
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
