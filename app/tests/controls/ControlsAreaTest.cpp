#include "../ButtonLook.h"
#include "../HiddenWindow.h"
#include "Checks.h"
#include "KeyboardRig.h"

#include "controls/ControlsArea.h"
#include "core/edit/TrackLockCommands.h"

#include <cstdlib>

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
    checkRow({"Record", "Select track", "Select all", "Dragging moves notes and patterns", "Velocity", "Glide",
              "Automation", "Playback Volume", "Mixer"});
    checkRow({"Cut", "Copy", "Paste", "Options", "Shuffle %", "Slower", "Faster", "Tempo", "Mixer"});
    CHECK(placeOf("Cut").getY() >= placeOf("Glide").getBottom());

    const auto between = [&](const char* left, const char* right) {
        return placeOf(left).withLeft(placeOf(left).getRight()).withRight(placeOf(right).getX());
    };

    const auto areas = layout::areaBounds();
    CHECK(placeOf("Cut").getX() + areas.controls.getX() == 389);

    const auto& fader = find<juce::Component>(rig.area, "Playback Volume");
    CHECK(rig.area.getLocalArea(&fader, fader.getLocalBounds()).getX() == placeOf("Tempo").getX());
    CHECK(fader.getY() == find<juce::Component>(rig.area, "Velocity number").getY());
    CHECK(placeOf("Dragging moves notes and patterns").getRight() == placeOf("Options").getRight());
    CHECK(between("Options", "Shuffle %").getWidth() >= look::size::gap);
    CHECK(between("Shuffle %", "Slower").getWidth() >= look::size::gap);
    CHECK(between("Faster", "Tempo").getWidth() >= look::size::gap);
    CHECK(between("Tempo", "Mixer").getWidth() >= look::size::gap);
}

namespace {
// The message over some of the controls.
struct MessageRig : ControlsRig {
    void say(const juce::String& newText)
    {
        text = newText;
        app.workspace.say(text);
        REQUIRE(message.isVisible());
        REQUIRE(message.getDescription() == text);
    }

    bool standsFrom(const juce::Component& first, const juce::Component& last) const
    {
        for (const auto* other : {&record, &volume, &tempo})
            CHECK_FALSE(message.getBounds().intersects(other->getBounds()));
        return message.getBounds() == first.getBounds().withRight(last.getRight());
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

    void showBack()
    {
        app.workspace.showSide(PatternSide::automation);
        deliverChanges();
    }

    const juce::Component& boxOf(const char* title) { return *find<juce::Slider>(area, title).getParentComponent(); }

    juce::String text;
    juce::Component& message = find<juce::Component>(area, "Message");
    const juce::Component& record = find(area, "Record");
    const juce::Component& track = find(area, "Select track");
    const juce::Component& velocity = boxOf("Velocity");
    const juce::Component& glide = find(area, "Glide");
    const juce::Component& automation = find(area, "Automation");
    const juce::Component& tempo = boxOf("Tempo");
    const juce::Component& volume = boxOf("Playback Volume");
    const juce::Component& cut = find(area, "Cut");
    const juce::Component& shuffle = boxOf("Shuffle %");
    const juce::Component& faster = find(area, "Faster");
};

// Letters are narrower on Windows than on a Mac. Each of these needs the same place on both.
const juce::String longName = // 100 letters, the most that a song can have.
    "NIGHT TRAIN TO THE CITY BY THE SEA IN EARLY DECEMBER RAIN, THE LONG VERSION FOR THE BAND, TAKE THREE";
const juce::String longWord = // The same, but no line can end in it.
    "Night_train_to_the_city_by_the_sea_in_early_December_rain,_the_long_version_for_the_band,_take_three";
const juce::String longText =
    "This sound was made with a newer version. Some of it will be missing, or it will sound different.";
} // namespace

TEST_CASE("a click reaches Automation and Tempo while a short message is there")
{
    MessageRig rig;
    HiddenWindow window{rig.area};
    for (const char* text : {"Saved Night bus.rib.", "Choose a sound first."}) {
        CAPTURE(text);
        rig.say(text);
        CHECK(rig.standsFrom(rig.velocity, rig.glide));
        CHECK(rig.isWhole());
    }
    REQUIRE(rig.song().tempo == Tempo{120});
    window.click(find<juce::Slider>(rig.area, "Tempo"), 1000); // In the middle.
    rig.deliverChanges();
    CHECK(std::abs(rig.song().tempo.value() - 160) <= 3); // A step of the mouse is as much.
    rig.type("Tempo", "90");
    CHECK(rig.song().tempo == Tempo{90});
    window.click(find(rig.area, "Automation"), 2000);
    CHECK(rig.app.workspace.side() == PatternSide::automation);
    CHECK(rig.message.isVisible());
}

TEST_CASE("the message to choose a sound goes as soon as the next key has one")
{
    MessageRig rig;
    auto& workspace = rig.app.workspace;
    const InstrumentNumber empty{static_cast<int>(rig.song().instruments.size()) + 1};
    workspace.setInstrument(empty);
    workspace.pressKey(Pitch{60});
    REQUIRE(rig.message.isVisible());
    REQUIRE(rig.message.getDescription() == "Choose a sound first.");
    REQUIRE(workspace.change(setTempo(Tempo{133})));
    CHECK(rig.message.isVisible());
    SUBCASE("a sound for this instrument")
    {
        REQUIRE(workspace.change(addInstrument({.name = "Second"})));
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("another instrument")
    {
        workspace.setInstrument(InstrumentNumber{1});
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("another instrument that has none either, and then a sound for it")
    {
        workspace.setInstrument(InstrumentNumber{empty.value() + 1});
        CHECK(rig.message.isVisible());
        REQUIRE(workspace.change(addInstrument({.name = "Second"})));
        CHECK(rig.message.isVisible());
        REQUIRE(workspace.change(addInstrument({.name = "Third"})));
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("a song that is opened, because its first instrument has one")
    {
        REQUIRE(workspace.openSong(songWithFourPatterns()).ok());
        REQUIRE(workspace.instrument() == InstrumentNumber{1});
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("the other one of two songs, and then this one again")
    {
        SongAside other;
        workspace.swapSong(other);
        CHECK_FALSE(rig.message.isVisible());
        workspace.swapSong(other);
        CHECK_FALSE(rig.message.isVisible());
    }
    SUBCASE("Track Lock, with which the track of the cursor chooses the instrument")
    {
        workspace.setInstrument(InstrumentNumber{trackCount + 1});
        REQUIRE(rig.message.isVisible());
        REQUIRE(workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
        REQUIRE(workspace.instrument() == InstrumentNumber{1});
        CHECK_FALSE(rig.message.isVisible());
    }
}

TEST_CASE("a longer message covers Automation, too, and the longest one also Track, All and Drag, and each is whole")
{
    MessageRig rig;
    rig.say(longText);
    CHECK(rig.standsFrom(rig.velocity, rig.automation));
    CHECK(rig.isWhole());
    for (const juce::String& text :
         {juce::String{"Saved Pond at midnight (new version 2).rib, but not in the Songs folder beside the app. It is "
                       "in C:\\Users\\Someone\\Documents\\Music\\Projects 2026\\Album\\Songs."},
          "Saved " + longName + ".rib.", "Saved " + longWord + ".rib."}) {
        CAPTURE(text);
        rig.say(text);
        CHECK(rig.standsFrom(rig.track, rig.automation));
        CHECK(rig.isWhole());
    }
}

TEST_CASE("the name of a song decides how much the message covers, also right after another message")
{
    REQUIRE(longName.length() == 100);
    REQUIRE(longWord.length() == 100);
    struct Case {
        juce::String name;
        int shortest, longest; // The longest one in the short place.
    };
    for (const auto& [name, shortest, longest] :
         {Case{longName, 45, 95}, Case{longWord, 20, 50}}) {
        CAPTURE(name);
        MessageRig rig;
        int longestInShortPlace = 0, longestWithAutomation = 0;
        for (int length = 1; length <= name.length(); ++length) {
            CAPTURE(length);
            rig.say("Saved " + name.substring(0, length) + ".rib.");
            CHECK(rig.isWhole());
            if (rig.standsFrom(rig.velocity, rig.glide)) {
                CHECK(longestInShortPlace == length - 1);
                longestInShortPlace = length;
            } else if (rig.standsFrom(rig.velocity, rig.automation)) {
                CHECK(std::max(longestInShortPlace, longestWithAutomation) == length - 1);
                longestWithAutomation = length;
            } else {
                CHECK(rig.standsFrom(rig.track, rig.automation));
            }
        }
        CHECK(longestWithAutomation > longestInShortPlace);
        CHECK(longestWithAutomation < name.length());
        CHECK(longestInShortPlace >= shortest);
        CHECK(longestInShortPlace < longest);
        rig.say("Saved Night bus.rib.");
        CHECK(rig.standsFrom(rig.velocity, rig.glide));
    }
}

TEST_CASE("on the back, Arm and Automation stay in reach beside a message, also when it says that the tempo stays")
{
    MessageRig rig;
    rig.showBack();
    rig.app.workspace.putAutomationNote({0, 0});
    rig.app.workspace.setArmed(true);
    rig.deliverChanges();
    rig.type("Tempo", "90");
    REQUIRE(rig.message.isVisible());
    rig.text = rig.message.getDescription();
    CHECK(rig.standsFrom(rig.shuffle, rig.faster));
    CHECK(rig.isWhole());
    rig.say("Saved " + longName + ".rib.");
    CHECK(rig.standsFrom(rig.cut, rig.faster));
    CHECK(rig.isWhole());
}

TEST_CASE("a message goes to its place on the other side when the pattern is turned over")
{
    MessageRig rig;
    rig.say("Saved Night bus.rib.");
    rig.press("Automation");
    REQUIRE(rig.message.isVisible());
    CHECK(rig.standsFrom(rig.shuffle, rig.faster));
    rig.press("Automation");
    REQUIRE(rig.message.isVisible());
    CHECK(rig.standsFrom(rig.velocity, rig.glide));
}

TEST_CASE("a message from before the page has its size, as at the start of the app, stands in its place after that")
{
    for (const auto& [text, last] : {std::pair{juce::String{"Choose a sound first."}, "Glide"},
                                     std::pair{longText, "Automation"}}) {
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

TEST_CASE("Record has a red dot, and lights up in red while it is on")
{
    ControlsRig rig;
    auto& record = find(rig.area, "Record");
    CHECK(pointsIn(record, look::colour::ribbitRed) > 100);
    CHECK(edgeOf(record) == look::colour::outline);

    rig.press("Record");
    CHECK(rig.app.workspace.isRecordOn());
    CHECK(rig.isLit("Record"));
    CHECK(pointsIn(record, look::colour::ribbitRed) > record.getWidth() * record.getHeight() / 2);
    CHECK(pointsIn(record, look::colour::text) > 100); // The dot, the word and the bar that says "on".

    rig.app.workspace.togglePlay();
    CHECK(rig.app.workspace.isRecording());
    rig.app.workspace.togglePlay();
    CHECK(rig.isLit("Record")); // For the next try.
    rig.press("Record");
    CHECK_FALSE(rig.app.workspace.isRecordOn());
    CHECK_FALSE(rig.isLit("Record"));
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
    for (const auto* title : {"Glide", "Cut", "Copy", "Paste", "Select track", "Select all"}) {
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
                                             "Paste", "Select track", "Select all"};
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
