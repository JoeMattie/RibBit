#include "../Messages.h"
#include "HeldLetters.h"

#include <array>
#include <initializer_list>
#include <string>

using namespace iconsequence;
using namespace iconsequence::test;

TEST_CASE("a held letter ends within a second when somebody chooses another keyboard")
{
    for (const bool hasTwoRows : {true, false}) {
        CAPTURE(hasTwoRows);
        HeldLetters rig(hasTwoRows);
        rig.press('Y');
        REQUIRE(rig.sounds());

        rig.isGerman = false;
        CHECK(rig.waitUntil([&rig] { return !rig.sounds(); }));
    }
}

TEST_CASE("the repeats of a held letter under another name end it, and play nothing themselves")
{
    for (const bool hasTwoRows : {true, false}) {
        CAPTURE(hasTwoRows);
        HeldLetters rig(hasTwoRows);
        const auto view = rig.range().getDescription();
        rig.press('Y');
        REQUIRE(rig.sounds());

        rig.isGerman = false;
        rig.heldForSystem.insert('Z'); // The name of the same key now. Y stays held for the system.
        rig.repeat('Z');
        CHECK_FALSE(rig.sounds());
        CHECK(rig.range().getDescription() == view);

        rig.letGoOf('Z');
        rig.press('D');
        CHECK(rig.sounds());
        rig.letGoOf('D');
        CHECK_FALSE(rig.sounds());
    }
}

TEST_CASE("a letter that goes up under another name ends at once, and the next press counts")
{
    for (const bool hasTwoRows : {true, false}) {
        CAPTURE(hasTwoRows);
        HeldLetters rig(hasTwoRows);
        rig.press('Y');
        REQUIRE(rig.sounds());

        rig.isGerman = false;
        rig.letGoOf('Z');
        CHECK_FALSE(rig.sounds());
        rig.press('D');
        CHECK(rig.sounds());
    }
}

TEST_CASE("a held letter that the new keyboard does not have ends too, and its repeats do not count")
{
    constexpr int oWithDots = 0xf6;
    HeldLetters rig;
    rig.press(oWithDots);
    REQUIRE(rig.sounds());

    rig.isGerman = false;
    rig.heldForSystem = {';'}; // Windows finds no key for the old letter now.
    REQUIRE(rig.waitUntil([&rig] { return !rig.sounds(); }));
    rig.repeat(';');
    CHECK_FALSE(rig.sounds());

    rig.letGoOf(';');
    rig.press(';');
    CHECK(rig.sounds());
}

TEST_CASE("Stop, Computer off and another window in front let go of every letter, until it is pressed again")
{
    struct End {
        std::string name;
        std::function<void(HeldLetters&)> use;
    };
    const std::array ends{End{"Stop", [](auto& rig) { rig.app.workspace.togglePlay(); }},
                          End{"Computer off and on again",
                              [](auto& rig) {
                                  click(rig.area, "Computer keys");
                                  click(rig.area, "Computer keys");
                              }},
                          End{"Another window", [](auto& rig) {
                                  rig.window.loseFocus();
                                  rig.waitUntil([&rig] { return !rig.sounds(); });
                                  rig.window.regainFocus();
                              }}};
    for (const auto& end : ends)
        for (const bool hasTwoRows : {true, false}) {
            CAPTURE(end.name);
            CAPTURE(hasTwoRows);
            HeldLetters rig(hasTwoRows);
            rig.app.workspace.togglePlay();
            REQUIRE(rig.app.workspace.isPlaying());
            const auto keysAtRest = rig.pictureOfKeys();
            const auto everything = keysAtRest.getBounds().toFloat();
            rig.press('D');
            rig.press('G');
            REQUIRE(rig.sounds());
            REQUIRE_FALSE(isSame(rig.pictureOfKeys(), keysAtRest, everything));

            end.use(rig);
            CHECK_FALSE(rig.sounds());
            CHECK(isSame(rig.pictureOfKeys(), keysAtRest, everything)); // None is drawn as held any more.
            rig.repeat('G');
            Rig::waitForTimers();
            rig.repeat('G');
            CHECK_FALSE(rig.sounds());

            rig.press('J'); // Another letter does not have to wait.
            CHECK(rig.sounds());
            rig.letGoOf('J');
            CHECK_FALSE(rig.sounds());

            rig.letGoOf('G');
            rig.press('G');
            CHECK(rig.sounds());
            rig.letGoOf('G');
            CHECK_FALSE(rig.sounds());
        }
}

TEST_CASE("a letter that only the system still takes for held leaves its shortcuts to others")
{
    HeldLetters rig;
    rig.press('Y');
    rig.app.toggles.setComputerKeysPlayNotes(false);
    const juce::KeyPress redo('Y', juce::ModifierKeys::ctrlModifier, 0);
    CHECK_FALSE(rig.area.windowKeys().keyPressed(redo, nullptr));
}

TEST_CASE("a letter that is still held after a swap of the keys or in another song leaves its shortcuts to others")
{
    for (const bool isSwapped : {true, false}) {
        CAPTURE(isSwapped);
        HeldLetters rig;
        const juce::KeyPress shortcut('D', juce::ModifierKeys::ctrlModifier, 0);
        rig.press('D');
        CHECK(rig.area.windowKeys().keyPressed(shortcut, nullptr)); // It is a repeat of the held key.
        if (isSwapped)
            rig.app.toggles.set(Toggle::twoRowKeyboard, false);
        else
            rig.openTwoColumns();
        CHECK_FALSE(rig.area.windowKeys().keyPressed(shortcut, nullptr));
        rig.repeat('D');
        CHECK_FALSE(rig.sounds());
        rig.letGoOf('D');
        rig.press('D');
        CHECK(rig.sounds());
    }
}

namespace {

/// Shift, Ctrl, Alt or Cmd goes down or up. On a Mac, JUCE then takes every letter for up until it repeats.
void changeModifier(HeldLetters& rig, bool isMac, bool goesDown)
{
    if (isMac)
        rig.heldForSystem.clear();
    rig.area.windowKeys().keyStateChanged(isMac || goesDown, nullptr);
}

const std::array modifiers{juce::ModifierKeys::shiftModifier, juce::ModifierKeys::ctrlModifier,
                           juce::ModifierKeys::altModifier, juce::ModifierKeys::commandModifier};

} // namespace

TEST_CASE("a key that went down for a shortcut plays nothing while it repeats alone, until it is pressed again")
{
    for (const bool hasTwoRows : {true, false})
        for (const bool isMac : {true, false})
            for (const int modifier : modifiers)
                for (const int letter : {'Z', 'X', 'C', 'V', 'S', '['}) {
                    CAPTURE(hasTwoRows);
                    CAPTURE(isMac);
                    CAPTURE(modifier);
                    CAPTURE(static_cast<char>(letter));
                    HeldLetters rig(hasTwoRows);
                    rig.isGerman = false;
                    rig.app.workspace.setWriting(true);
                    const auto view = rig.range().getDescription();
                    auto& keys = rig.area.windowKeys();
                    const juce::KeyPress shortcut(letter, modifier, 0);

                    changeModifier(rig, isMac, true);
                    for (const bool isRepeating : {false, true, true}) {
                        rig.isRepeating = isRepeating;
                        rig.heldForSystem.insert(letter);
                        keys.keyStateChanged(true, nullptr);
                        CHECK_FALSE(keys.keyPressed(shortcut, nullptr));
                        if (isMac) // With Cmd, JUCE says at once that the letter is up.
                            rig.letGoOf(letter);
                    }
                    changeModifier(rig, isMac, false);
                    rig.press(letter);
                    rig.repeat(letter);
                    CHECK_FALSE(keys.keyPressed(juce::KeyPress(letter), nullptr)); // Others need the arrows' repeats.
                    CHECK_FALSE(rig.sounds());
                    CHECK_FALSE(rig.app.editor.canUndo());
                    CHECK(rig.range().getDescription() == view);
                    CHECK_FALSE(keys.keyPressed(shortcut, nullptr)); // Others can still have it.

                    rig.letGoOf(letter);
                    rig.isRepeating = false;
                    rig.press(letter);
                    CHECK(rig.sounds() == (letter != '['));
                    CHECK((rig.range().getDescription() == view) == (letter != '['));
                }
}

TEST_CASE("Shift, Ctrl, Alt or Cmd that comes and goes while a letter is held begins no second note")
{
    for (const bool hasTwoRows : {true, false})
        for (const bool isMac : {true, false})
            for (const int modifier : modifiers) {
                CAPTURE(hasTwoRows);
                CAPTURE(isMac);
                CAPTURE(modifier);
                HeldLetters rig(hasTwoRows);
                rig.isGerman = false;
                rig.app.workspace.setWriting(true);
                rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
                rig.press('Z');
                REQUIRE(rig.sounds());

                rig.isRepeating = true;
                changeModifier(rig, isMac, true);
                CHECK(rig.sounds() != isMac); // There, the note ends with the change.
                rig.heldForSystem.insert('Z');
                rig.area.windowKeys().keyStateChanged(true, nullptr);
                rig.area.windowKeys().keyPressed(juce::KeyPress('Z', modifier, 0), nullptr);
                changeModifier(rig, isMac, false);
                rig.press('Z');
                rig.repeat('Z');
                CHECK(rig.sounds() != isMac);
                rig.letGoOf('Z');
                CHECK_FALSE(rig.sounds());
                CHECK(rig.noteAt(0, 0) != nullptr);
                CHECK(rig.noteAt(0, 1) == nullptr);

                rig.isRepeating = false;
                rig.press('Z');
                CHECK(rig.sounds());
                CHECK(rig.noteAt(0, 1) != nullptr);
            }
}

TEST_CASE("the tooltip of Computer soon names the octave keys of another keyboard, also while Computer is off")
{
    bool isGerman = false;
    KeyboardRig rig(std::make_unique<juce::PropertySet>(), [&isGerman](char place) {
        return isGerman && place == '[' ? U'\u00fc' : letterOnUsKeyboard(place);
    });
    REQUIRE_FALSE(rig.app.toggles.computerKeysPlayNotes());
    const auto names = [&rig](const char* keys) {
        return find(rig.area, "Computer keys").getTooltip().contains(juce::String::fromUTF8(keys));
    };
    REQUIRE(names(" [ and ] change the octave"));
    isGerman = true;
    CHECK(rig.waitUntil([&] { return names(" \xc3\x9c and ] change the octave"); }));
}

TEST_CASE("a key that the system never reports as down plays once, however long it repeats")
{
    HeldLetters rig;
    rig.app.workspace.setWriting(true);
    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
    const auto notesWritten = [&] {
        rig.deliverChanges();
        int notes = 0;
        for (int step = 0; step < stepCount; ++step)
            notes += rig.noteAt(0, step) != nullptr ? 1 : 0;
        return notes;
    };
    const auto repeatForAWhile = [&] {
        rig.repeat('D');
        Rig::waitForTimers();
        rig.repeat('D');
    };
    repeatForAWhile();
    CHECK(notesWritten() == 1);
    CHECK(rig.sounds());

    click(rig.area, "Computer keys");
    click(rig.area, "Computer keys");
    repeatForAWhile();
    CHECK(notesWritten() == 1);
    CHECK_FALSE(rig.sounds());

    rig.letGoOf('D');
    repeatForAWhile();
    CHECK(notesWritten() == 2);
    rig.letGoOf('D');
    CHECK_FALSE(rig.sounds());
}

TEST_CASE("the number pad plays nothing where JUCE has codes of its own for it")
{
    HeldLetters rig;
    for (const int key : {juce::KeyPress::numberPadDivide, juce::KeyPress::numberPadSubtract,
                          juce::KeyPress::numberPadDecimalPoint, juce::KeyPress::numberPad1})
        rig.press(key);
    CHECK_FALSE(rig.sounds());
}

#if JUCE_WINDOWS
namespace {

/// What Windows tells the app about the keys while it hands over a key press.
class KeysAtPress {
public:
    explicit KeysAtPress(std::initializer_list<int> down)
    {
        REQUIRE(GetKeyboardState(before.data()) != 0);
        auto now = before;
        for (const int key : down)
            now.at(static_cast<std::size_t>(key)) = 0x80;
        REQUIRE(SetKeyboardState(now.data()) != 0);
    }
    ~KeysAtPress() { SetKeyboardState(before.data()); }
    KeysAtPress(const KeysAtPress&) = delete;
    KeysAtPress& operator=(const KeysAtPress&) = delete;

private:
    std::array<BYTE, 256> before{};
};

} // namespace

TEST_CASE("the number pad plays nothing on Windows either, where JUCE reports it like the main block")
{
    HeldLetters rig;
    rig.app.workspace.setWriting(true);
    const auto playedWith = [&](int letter, std::initializer_list<int> down) {
        const KeysAtPress keys(down);
        rig.repeat(letter);
        rig.letGoOf(letter);
        const bool isWritten = rig.app.editor.canUndo();
        if (isWritten)
            rig.app.workspace.undo();
        rig.deliverChanges();
        return isWritten;
    };
    const auto mainKeyOf = [](wchar_t letter) { return VkKeyScanW(letter) & 0xff; };
    CHECK_FALSE(playedWith('-', {VK_SUBTRACT}));
    CHECK(playedWith('-', {mainKeyOf(L'-')}));
    CHECK(playedWith('-', {})); // A tap so short that the key is up already.
    rig.isGerman = false;
    CHECK_FALSE(playedWith('/', {VK_DIVIDE}));
    CHECK_FALSE(playedWith('.', {VK_DECIMAL}));
    CHECK(playedWith('.', {VK_DECIMAL, mainKeyOf(L'.')}));
}
#endif
