#include "../Messages.h"
#include "../synth/HiddenWindow.h"
#include "KeyboardRig.h"

#include <array>
#include <initializer_list>
#include <set>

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
