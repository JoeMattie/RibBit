#include "PageWithButtons.h"
#include "controls/TypedNumber.h"
#include "keyboard/ComputerKeyboard.h"
#include "keyboard/ComputerKeys.h"
#include "mixer/VolumeSlider.h"
#include "synth/ControlTile.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Keys go the way that JUCE sends them, as they are on the keyboard that this computer uses now.
struct HotkeyPage : PageWithButtons {
    HotkeyPage() { clickSlot(start); }

    void typeAt(char place)
    {
        const auto letter = systemLetterAt(place);
        const auto key = keyAtPlace(place, [](char at) { return systemLetterAt(at); });
        type(juce::KeyPress{key.keyCode, {}, static_cast<juce::juce_wchar>(letter)});
        letGo();
    }
    void typeKey(int keyCode)
    {
        type(keyCode);
        letGo();
    }
    void letGo()
    {
        window.getPeer()->handleKeyUpOrDown(false);
        deliverMessages();
    }

    void clickText(const juce::String& text)
    {
        for (auto* button : all<juce::Button>())
            if (button->getButtonText() == text)
                return clickAt(*button, button->getLocalBounds().toFloat().getCentre());
        FAIL("No button says ", text);
    }

    /// Whether the 1 shortcut empties the slot of the cursor. Puts the note back.
    bool canClear()
    {
        const Song before = app.editor.song();
        typeAt('1');
        const bool isCleared = app.editor.song() != before;
        if (isCleared)
            workspace.undo();
        deliverMessages();
        return isCleared;
    }
    /// The same for the key of Stop note, in the row under it.
    bool canStopNote()
    {
        const Song before = app.editor.song();
        typeAt('T');
        const bool isChanged = app.editor.song() != before;
        if (isChanged)
            workspace.undo();
        deliverMessages();
        return isChanged;
    }
    /// The same for the key of Play. Stops again.
    bool canPlay()
    {
        typeKey(juce::KeyPress::F1Key);
        const bool isPlaying = workspace.isPlaying();
        if (isPlaying)
            workspace.togglePlay();
        deliverMessages();
        return isPlaying;
    }
};

} // namespace

TEST_CASE("a key does nothing while a panel covers its button")
{
    HotkeyPage rig;
    CHECK(rig.canPlay());
    CHECK(rig.canClear());
    CHECK(rig.canStopNote());

    rig.clickText("Edit");
    REQUIRE(rig.isPanelOpen());
    CHECK(rig.canPlay());
    auto& clear = find(rig.page, "Delete notes");
    REQUIRE(clear.isEnabled());
    REQUIRE(rig.page.getComponentAt(rig.page.getLocalArea(&clear, clear.getLocalBounds()).getCentre()) == &clear);
    REQUIRE(find<juce::Component>(rig.page, "Edit target").getDescription() == "Notes");
    const auto before = rig.app.editor.song();
    auto expected = rig.workspace.shownSlots();
    REQUIRE(rig.noteAt(rig.start.track, rig.start.step));
    expected.at(rig.start) = Empty{};
    rig.typeAt('1');
    CHECK(rig.workspace.shownSlots() == expected);
    rig.workspace.undo();
    rig.deliverChanges();
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.canStopNote());

    rig.clickText("Mixer");
    REQUIRE(rig.isPanelOpen());
    CHECK(rig.canPlay());
    CHECK(rig.canClear());
    CHECK_FALSE(rig.canStopNote());

    // At once, also while clicks wait because one has just closed something.
    rig.clickText("Mixer");
    CHECK(find(rig.page, "Instrument Edit").getToggleState());
    rig.clickButton("Instrument Edit");
    REQUIRE_FALSE(rig.isPanelOpen());
    CHECK(rig.canStopNote());
}

TEST_CASE("no key of the shelf counts in the Song window or while Options is open")
{
    for (const char* text : {"Song", "Options"}) {
        CAPTURE(text);
        HotkeyPage rig;
        rig.clickText(text);
        CHECK_FALSE(rig.canPlay());
        CHECK_FALSE(rig.canClear());
        CHECK_FALSE(rig.canStopNote());
    }
}

TEST_CASE("while a number is typed, no key of the shelf counts, and then the digits rest until a click into the notes")
{
    HotkeyPage rig;
    rig.clickButton("Tempo");
    auto& number = find<TypedNumber>(rig.page, "Tempo number");
    rig.clickAt(number, number.getLocalBounds().toFloat().getCentre());
    REQUIRE(number.isBeingEdited());
    CHECK_FALSE(rig.canPlay());
    CHECK_FALSE(rig.canStopNote());
    CHECK_FALSE(rig.canClear());

    rig.typeKey(juce::KeyPress::returnKey);
    REQUIRE_FALSE(number.isBeingEdited());
    REQUIRE(number.hasKeyboardFocus(true));
    CHECK_FALSE(rig.canClear());
    CHECK(rig.canPlay());
    CHECK(rig.canStopNote());

    rig.clickSlot(PageWithButtons::start);
    CHECK(rig.canClear());
}

TEST_CASE("the digits rest while a slider is chosen with the keyboard, but not after the mouse has dragged it")
{
    HotkeyPage rig;
    auto& slider = find<mixer::VolumeSlider>(rig.page, "Playback Volume");
    slider.grabKeyboardFocus();
    deliverMessages();
    REQUIRE(slider.hasKeyboardFocus(false));
    CHECK_FALSE(rig.canClear());
    CHECK(rig.canPlay());

    const auto middle = slider.getLocalBounds().toFloat().getCentre();
    rig.window.pressAt(slider, middle, rig.time += 1000);
    rig.window.dragTo(slider, middle.translated(20, 0), rig.time += 50);
    deliverMessages();
    CHECK_FALSE(rig.canClear()); // The mouse still holds it.
    rig.window.releaseAt(slider, middle.translated(20, 0), rig.time += 50);
    deliverMessages();
    REQUIRE(slider.hasKeyboardFocus(false));
    CHECK(rig.canClear());
}

TEST_CASE("while a note is dragged, no key of the shelf changes the song")
{
    HotkeyPage rig;
    rig.pressSlot(PageWithButtons::start);
    rig.window.dragTo(rig.grid, rig.centreOf({6, 12}), rig.time += 1000);
    deliverMessages();
    const Song before = rig.app.editor.song();
    for (const char place : std::string_view{"12345QWERTASDFGZXCVB"})
        rig.typeAt(place);
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.workspace.isHalfDone());
    rig.type(juce::KeyPress::escapeKey);
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("the playing bank keeps the two-semitone shortcuts without showing two more buttons")
{
    HotkeyPage rig;
    for (const char* title : {"Transpose up 2 semitones", "Transpose down 2 semitones"})
        CHECK_FALSE(find(rig.page, title).isShowing());
    rig.typeAt('S');
    REQUIRE(rig.noteAt(rig.start.track, rig.start.step));
    CHECK(rig.noteAt(rig.start.track, rig.start.step)->pitch == Pitch{62});
    rig.typeAt('X');
    CHECK(rig.app.editor.song() == rig.song);
    rig.clickButton("Computer keys");
    rig.clickButton("Write notes");
    rig.typeAt('S');
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("the 1 shortcut leaves notes alone while typing a Synth value")
{
    HotkeyPage rig;
    rig.clickButton("Instrument Edit");
    rig.clickPickerEdit();
    auto& tune = find<ControlTile>(rig.page, "Sound Tune");
    tune.grabKeyboardFocus();
    REQUIRE(tune.hasKeyboardFocus(false));
    const auto before = rig.app.editor.song();
    rig.typeAt('1');
    CHECK(tune.isTyping());
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("the 1 shortcut leaves the song alone when Patterns owns the edit bar")
{
    for (const char key : {'1', '2', '3'}) {
        CAPTURE(key);
        HotkeyPage rig;
        rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 22.0f});
        REQUIRE(find<juce::Component>(rig.page, "Edit target").getDescription() == "Patterns");
        REQUIRE_FALSE(find(rig.page, "Delete notes").isShowing());
        REQUIRE(rig.workspace.isNoteSelected());
        REQUIRE(rig.noteAt(rig.start.track, rig.start.step));
        const auto before = rig.app.editor.song();
        rig.typeAt(key);
        CHECK(rig.app.editor.song() == before);
        CHECK_FALSE(rig.workspace.isHalfDone());
        CHECK(find<juce::Component>(rig.page, "Edit target").getDescription() == "Patterns");
    }
}

TEST_CASE("T adds an automation event after leaving Piano")
{
    HotkeyPage rig;
    rig.clickButton("Automation");
    REQUIRE_FALSE(rig.workspace.shownAutomation().contains(rig.start));
    rig.typeAt('T');
    CHECK(rig.workspace.shownAutomation().contains(rig.start));
}
