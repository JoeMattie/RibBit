#include "KeyboardRig.h"

#include "controls/LeftShelf.h"

#include <array>
#include <string_view>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// The places of the keys that carry a letter, and the buttons that they press.
constexpr std::string_view places = "`~12345QWERTASDFGZXCVB";

struct ComputerKeyboard {
    const char* name;
    std::u32string_view letters; // In the order of the places.

    char32_t operator()(char place) const { return letters[places.find(place)]; }
};
constexpr ComputerKeyboard us{"US", U"`~12345qwertasdfgzxcvb"};
constexpr ComputerKeyboard german{"German", U"^\u00b012345qwertasdfgyxcvb"};
constexpr ComputerKeyboard french{"French", U"\u00b2\u00b3&\u00e9\"'(azertqsdfgwxcvb"};

struct Hotkey {
    char place; // Or the number of a key of the first row.
    const char* title;
};
constexpr std::array firstRow{Hotkey{'`', "Back to start"}, Hotkey{1, "Play"}, Hotkey{2, "Loop"}, Hotkey{3, "Undo"},
                              Hotkey{4, "Redo"}};
constexpr std::array otherRows{
    Hotkey{'1', "Delete notes"},
    Hotkey{'2', "Clone notes"},
    Hotkey{'3', "Clone notes to the right"},
    Hotkey{'4', "Step back"},
    Hotkey{'5', "Step forward"},
    Hotkey{'Q', "Rotate"},
    Hotkey{'E', "Select between two slots"},
    Hotkey{'R', "Pattern break"},
    Hotkey{'T', "Stop note"},
    Hotkey{'A', "Transpose up a semitone"},
    Hotkey{'S', "Transpose up 2 semitones"},
    Hotkey{'D', "Transpose up 3 semitones"},
    Hotkey{'F', "Transpose up 5 semitones"},
    Hotkey{'G', "Transpose up an octave"},
    Hotkey{'Z', "Transpose down a semitone"},
    Hotkey{'X', "Transpose down 2 semitones"},
    Hotkey{'C', "Transpose down 3 semitones"},
    Hotkey{'V', "Transpose down 5 semitones"},
    Hotkey{'B', "Transpose down an octave"},
};

std::vector<Hotkey> allHotkeys()
{
    std::vector<Hotkey> all{firstRow.begin(), firstRow.end()};
    all.insert(all.end(), otherRows.begin(), otherRows.end());
    return all;
}

/// All that a button of the shelf can change.
struct State {
    Song song;
    SlotRect selection;
    int step;
    bool isPlaying, isLooping, isCloning, isSelecting, isRotating, canUndo, canRedo;

    friend bool operator==(const State&, const State&) = default;
};

struct HotkeyRig : Rig {
    explicit HotkeyRig(ComputerKeyboard keyboardToUse = us) : keyboard(keyboardToUse), area(app, keyboard)
    {
        const auto place = layout::areaBounds().shelf;
        area.setSize(place.getWidth(), place.getHeight());

        // So that every button has something to do.
        app.workspace.togglePlay();
        runSteps(3);
        app.workspace.togglePlay();
        put(0, 2, noteWith(60));
        put(1, 3, noteWith(64));
        put(9, 9, noteWith(48));
        app.workspace.undo();
        app.workspace.select(SlotRect::spanning({0, 2}, {1, 4}));
        deliverChanges();
    }

    int codeOf(char place) const
    {
        const std::array functionKeys{juce::KeyPress::F1Key, juce::KeyPress::F2Key, juce::KeyPress::F3Key,
                                      juce::KeyPress::F4Key};
        const bool isInFirstRow = place >= 1 && place <= 4;
        return isInFirstRow ? functionKeys[static_cast<std::size_t>(place - 1)] : static_cast<int>(keyboard(place));
    }

    /// Returns whether the shelf used the key.
    bool press(char place, int modifiers = 0)
    {
        area.windowKeys().isKeyDown = [](int) { return true; };
        const bool isUsed = area.windowKeys().keyPressed({codeOf(place), modifiers, 0}, nullptr);
        deliverChanges();
        return isUsed;
    }
    void letGo()
    {
        area.windowKeys().isKeyDown = [](int) { return false; };
        area.windowKeys().keyStateChanged(false, nullptr);
        deliverChanges();
    }
    bool type(char place, int modifiers = 0)
    {
        const bool isUsed = press(place, modifiers);
        letGo();
        return isUsed;
    }

    State state()
    {
        const Workspace& now = app.workspace;
        return {.song = app.editor.song(),
                .selection = now.selection(),
                .step = now.playhead().step,
                .isPlaying = now.isPlaying(),
                .isLooping = now.isLooping(),
                .isCloning = now.isCloning(),
                .isSelecting = now.isSelecting(),
                .isRotating = find(area, "Rotate").getToggleState(),
                .canUndo = app.editor.canUndo(),
                .canRedo = app.editor.canRedo()};
    }

    ComputerKeyboard keyboard;
    LeftShelf area;
};

State stateAfterClick(const char* title)
{
    HotkeyRig rig;
    click(rig.area, title);
    rig.deliverChanges();
    return rig.state();
}

} // namespace

TEST_CASE("each of the 24 keys does what a click on its button does, on every keyboard")
{
    const State before = HotkeyRig{}.state();
    const auto all = allHotkeys();
    REQUIRE(all.size() == ShelfHotkeys::count - 1);
    for (const auto& [place, title] : all) {
        CAPTURE(title);
        const State clicked = stateAfterClick(title);
        CHECK(clicked != before);
        for (const auto& keyboard : {us, german, french}) {
            CAPTURE(keyboard.name);
            HotkeyRig rig{keyboard};
            CHECK(rig.type(place));
            CHECK(rig.state() == clicked);
        }
    }
}

TEST_CASE("the keys lie like the buttons, from the left and from the top")
{
    HotkeyRig rig;
    const auto all = allHotkeys();
    int index = 0;
    for (const auto& key : all) {
        CAPTURE(key.title);
        const auto place = find(rig.area, key.title).getBounds();
        CHECK(place.getX() == find(rig.area, all[static_cast<std::size_t>(index % 5)].title).getX());
        CHECK(place.getY() == find(rig.area, all[static_cast<std::size_t>(index / 5 * 5)].title).getY());
        index += key.place == 'Q' ? 2 : 1;
    }
}

TEST_CASE("with Shift, only the key to the left of 1 counts, whatever stands there then")
{
    for (const auto& keyboard : {us, german, french}) {
        CAPTURE(keyboard.name);
        const State clicked = stateAfterClick("Back to start");
        // Windows reports the letter without Shift and a Mac the one with it.
        for (const char place : {'`', '~'}) {
            HotkeyRig rig{keyboard};
            CHECK(rig.type(place, juce::ModifierKeys::shiftModifier));
            CHECK(rig.state() == clicked);
        }
        HotkeyRig rig{keyboard};
        const State before = rig.state();
        for (const auto& [place, title] : allHotkeys()) {
            CAPTURE(title);
            if (place != '`')
                CHECK_FALSE(rig.type(place, juce::ModifierKeys::shiftModifier));
        }
        CHECK(rig.state() == before);
    }
}

TEST_CASE("with Ctrl, Alt or Cmd, no key belongs to the shelf")
{
    using Mods = juce::ModifierKeys;
    HotkeyRig rig;
    const State before = rig.state();
    for (const int modifiers : {static_cast<int>(Mods::ctrlModifier), static_cast<int>(Mods::altModifier),
                                static_cast<int>(Mods::commandModifier), Mods::ctrlModifier | Mods::shiftModifier}) {
        CAPTURE(modifiers);
        for (const auto& [place, title] : allHotkeys()) {
            CAPTURE(title);
            CHECK_FALSE(rig.type(place, modifiers));
        }
    }
    CHECK(rig.state() == before);
}

TEST_CASE("while Computer is on, its two rows of letters are for the piano, and all other keys go on")
{
    HotkeyRig rig;
    rig.app.toggles.setComputerKeysPlayNotes(true);
    const State before = rig.state();
    constexpr std::string_view ofPiano = "ASDFGZXCVB";
    for (const char place : ofPiano) {
        CAPTURE(place);
        CHECK_FALSE(rig.type(place));
        CHECK(rig.state() == before);
    }
    CHECK(find(rig.area, "Transpose up a semitone").isEnabled()); // Its button works as always.

    for (const auto& [place, title] : allHotkeys()) {
        if (ofPiano.find(place) != std::string_view::npos)
            continue;
        CAPTURE(title);
        HotkeyRig other;
        other.app.toggles.setComputerKeysPlayNotes(true);
        CHECK(other.type(place));
        CHECK(other.state() == stateAfterClick(title));
    }
}

TEST_CASE("a held key counts once, and only the two steps repeat")
{
    for (const auto& [place, title] : allHotkeys()) {
        CAPTURE(title);
        HotkeyRig rig;
        rig.press(place);
        const State once = rig.state();
        CHECK(rig.press(place)); // The computer repeats it.
        CHECK(rig.press(place));
        const bool repeats = place == '4' || place == '5';
        CHECK((rig.state() != once) == repeats);
        rig.letGo();
    }

    HotkeyRig rig;
    rig.app.workspace.select(SlotRect::single({0, 8}));
    for (int times = 0; times < 3; ++times)
        rig.press('5');
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 11});
    rig.letGo();
    rig.press('4');
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 10});
}

TEST_CASE("a held step sounds until its key goes up")
{
    HotkeyRig rig;
    rig.app.toggles.set(Toggle::hearStep, true);
    rig.app.workspace.select(SlotRect::single({0, 1}));
    rig.press('5');
    REQUIRE(rig.noteAt(0, 2) != nullptr);
    auto& button = find(rig.area, "Step forward");
    CHECK(button.isDown());
    rig.runSteps(8);
    CHECK(rig.run(1000) > silent);
    rig.letGo();
    CHECK_FALSE(button.isDown());
    rig.runSteps(8);
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("the key of a grey button does nothing, and does not begin to count while it is held")
{
    HotkeyRig rig;
    rig.app.workspace.select(SlotRect::single({5, 5}));
    REQUIRE_FALSE(find(rig.area, "Delete notes").isEnabled());
    const Song before = rig.app.editor.song();
    CHECK(rig.press('1')); // Used all the same, or a Mac would beep.
    rig.app.workspace.select(SlotRect::single({0, 2}));
    REQUIRE(find(rig.area, "Delete notes").isEnabled());
    rig.press('1');
    CHECK(rig.app.editor.song() == before);
    rig.letGo();
    rig.type('1');
    CHECK(rig.app.editor.song() != before);
}

TEST_CASE("while Clone or Select waits, its own key ends it, and the first three keys of the first row still work")
{
    for (const char place : {'2', 'E'}) {
        CAPTURE(place);
        HotkeyRig rig;
        rig.type(place);
        REQUIRE(rig.app.workspace.isHalfDone());
        const Song before = rig.app.editor.song();
        for (const char key : std::string_view{"13QWRTASDFGZXCVB\3\4"})
            rig.type(key);
        CHECK(rig.app.editor.song() == before);
        CHECK(rig.app.workspace.isHalfDone());
        rig.type(1);
        CHECK(rig.app.workspace.isPlaying());
        rig.type(place);
        CHECK_FALSE(rig.app.workspace.isHalfDone());
    }
}

TEST_CASE("each button knows what its key says on the keyboard in use, and forgets it while the piano has the key")
{
    for (const auto& [keyboard, first, rows] : {std::tuple{us, U'~', "12345QERTASDFGZXCVB"},
                                                {german, U'^', "12345QERTASDFGYXCVB"},
                                                {french, U'\u00b2', "12345AERTQSDFGWXCVB"}}) {
        CAPTURE(keyboard.name);
        HotkeyRig rig{keyboard};
        const auto keyOf = [&rig](const char* title) {
            return dynamic_cast<ToolButton&>(find(rig.area, title)).keyNow();
        };
        CHECK(keyOf("Back to start") == juce::String::charToString(static_cast<juce::juce_wchar>(first)));
        CHECK(keyOf("Play") == "F1");
        CHECK(keyOf("Redo") == "F4");
        juce::String shown;
        for (const auto& key : otherRows)
            shown += keyOf(key.title);
        CHECK(shown == rows);

        rig.app.toggles.setComputerKeysPlayNotes(true);
        shown.clear();
        for (const auto& key : otherRows)
            shown += keyOf(key.title);
        CHECK(shown == juce::String(rows).substring(0, 9));
    }
}
