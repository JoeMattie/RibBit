#include "../Messages.h"
#include "../synth/HiddenWindow.h"
#include "KeyboardRig.h"

#include <array>
#include <initializer_list>
#include <set>
#include <string>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Two keyboards on which some keys have other letters, such as Y and Z.
struct ChosenKeyboard {
    char32_t operator()(char place) const
    {
        switch (isGerman ? place : 0) {
        case 'Z':
            return U'y';
        case ';':
            return U'\u00f6';
        case '/':
            return U'-';
        default:
            return letterOnUsKeyboard(place);
        }
    }
    bool isGerman = true;
};

/// The keys in a window, and a system that says which letters are held. After a change of the keyboard, it goes on
/// saying so for a letter that went up under another name.
struct HeldLetters : ChosenKeyboard, KeyboardRig {
    explicit HeldLetters(bool hasTwoRows = true)
        : KeyboardRig(std::make_unique<juce::PropertySet>(), std::ref(static_cast<ChosenKeyboard&>(*this)))
    {
        app.toggles.set(Toggle::twoRowKeyboard, hasTwoRows);
        app.toggles.setComputerKeysPlayNotes(true);
        app.workspace.setWriting(false);
        area.windowKeys().isKeyDown = [this](int letter) { return heldForSystem.contains(letter); };
    }

    void press(int letter)
    {
        heldForSystem.insert(letter);
        repeat(letter, 1);
    }
    /// What a key does while it is held.
    void repeat(int letter, int times = 3)
    {
        for (int time = 0; time < times; ++time) {
            area.windowKeys().keyStateChanged(true, nullptr);
            area.windowKeys().keyPressed(juce::KeyPress(letter), nullptr);
        }
    }
    void letGoOf(int letter)
    {
        heldForSystem.erase(letter);
        area.windowKeys().keyStateChanged(false, nullptr);
    }

    bool sounds()
    {
        runSteps(1);
        return run(1000) > silent;
    }

    std::set<int> heldForSystem;
    HiddenWindow window{area};
};

} // namespace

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
        CHECK(rig.range().getDescription() == view); // On the piano, Z changes the octave.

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
    for (const auto& end : ends) {
        CAPTURE(end.name);
        HeldLetters rig;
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
