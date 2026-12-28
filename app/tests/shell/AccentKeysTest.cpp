#include "../HiddenWindow.h"
#include "../Messages.h"
#include "keyboard/ComputerKeyboard.h"

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

TEST_CASE("accent keys count in the window of the app, but not while a text is typed there or in another window")
{
    juce::Component content;
    content.setSize(100, 100);
    juce::TextEditor field;
    field.setBounds(content.getLocalBounds());
    content.addAndMakeVisible(field);
    HiddenWindow window{content};
    int ofThisWindow = 0, ofAnother = 0;
    window.nativeHandle = &ofThisWindow;

    CHECK(AccentKeys::countAt(&ofThisWindow));
    CHECK_FALSE(AccentKeys::countAt(&ofAnother));
    CHECK_FALSE(AccentKeys::countAt(nullptr));

    field.grabKeyboardFocus();
    REQUIRE(field.hasKeyboardFocus(false));
    CHECK_FALSE(AccentKeys::countAt(&ofThisWindow));
    field.giveAwayKeyboardFocus();
    CHECK(AccentKeys::countAt(&ofThisWindow));
}

#if JUCE_WINDOWS
namespace {

/// A real window of JUCE that is never shown. It gets key presses as the system sends them to the app.
struct KeyLog final : juce::Component {
    KeyLog()
    {
        setSize(100, 100);
        addToDesktop(0);
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        codes.push_back(key.getKeyCode());
        repeats.push_back(isRepeatOfHeldKey().value());
        areBesideBracket.push_back(isFromPlace('\\').value());
        text += juce::String::charToString(key.getTextCharacter());
        return true;
    }

    void send(UINT message, UINT scanCode, UINT flags = 0)
    {
        const UINT virtualKey = MapVirtualKeyW(scanCode, MAPVK_VSC_TO_VK);
        PostMessageW(static_cast<HWND>(getWindowHandle()), message, virtualKey,
                     static_cast<LPARAM>(1u | (scanCode << 16) | flags));
        MSG next;
        while (PeekMessageW(&next, nullptr, 0, 0, PM_REMOVE) != 0) {
            TranslateMessage(&next); // Makes the letters, as in the running app.
            DispatchMessageW(&next);
        }
    }
    void press(UINT scanCode)
    {
        constexpr UINT isRepeat = 0x40000000, goesUp = 0xc0000000;
        send(WM_KEYDOWN, scanCode);
        send(WM_KEYDOWN, scanCode, isRepeat);
        send(WM_KEYUP, scanCode, goesUp);
    }

    std::vector<int> codes;
    std::vector<bool> repeats;
    std::vector<bool> areBesideBracket;
    juce::String text;
};

/// The keyboard of this program while it lives. No other program sees it.
class ChosenKeyboard {
public:
    explicit ChosenKeyboard(const char* name)
    {
        std::array<HKL, 32> inUse{};
        GetKeyboardLayoutList(static_cast<int>(inUse.size()), inUse.data());
        chosen = LoadKeyboardLayoutA(name, KLF_NOTELLSHELL);
        isNew = std::ranges::find(inUse, chosen) == inUse.end();
        ActivateKeyboardLayout(chosen, 0);
        REQUIRE(GetKeyboardLayout(0) == chosen);
    }
    ~ChosenKeyboard()
    {
        ActivateKeyboardLayout(before, 0);
        if (isNew)
            UnloadKeyboardLayout(chosen); // Or it would stay in the person's list of keyboards.
    }
    ChosenKeyboard(const ChosenKeyboard&) = delete;
    ChosenKeyboard& operator=(const ChosenKeyboard&) = delete;

private:
    HKL before = GetKeyboardLayout(0);
    HKL chosen = nullptr;
    bool isNew = false;
};

} // namespace

TEST_CASE("on Windows, an accent key comes once like any other key, and leaves the next letter without an accent")
{
    struct Case {
        const char* keyboard;
        char place;
        UINT scanCode;
        juce::juce_wchar accent;
    };
    constexpr UINT keyOfE = 0x12;
    for (const auto& now : {Case{"0000040C", '[', 0x1a, U'^'},          // French
                            Case{"0000041D", ']', 0x1b, U'\u00a8'}}) { // Swedish, two dots
        CAPTURE(now.keyboard);
        const ChosenKeyboard keyboard{now.keyboard};
        REQUIRE(systemLetterAt(now.place) == static_cast<char32_t>(now.accent));
        const AccentKeys accentKeys;
        KeyLog window;
        window.press(now.scanCode);
        REQUIRE(window.codes.size() == 1);
        CHECK(window.codes.front() == static_cast<int>(now.accent));

        window.send(WM_KEYDOWN, keyOfE);
        CHECK(window.text == juce::String::charToString(now.accent) + "e");
    }
}

TEST_CASE("on Windows, the keys for the octave come once on a US keyboard too")
{
    const ChosenKeyboard keyboard{"00000409"};
    const AccentKeys accentKeys;
    KeyLog window;
    window.send(WM_KEYDOWN, 0x1a);
    window.send(WM_KEYDOWN, 0x1b);
    CHECK(window.text == "[]");
}

TEST_CASE("on Windows, the main window listens for accent keys")
{
    // The listener for accent keys is also the only one that knows a repeat, and that is so on every keyboard. One that
    // a test chooses may not last while a main window is made.
    constexpr UINT keyOfZ = 0x2c;
    const MainWindow mainWindow{std::make_unique<juce::Component>()};
    KeyLog window;
    window.press(keyOfZ);
    CHECK(window.repeats == std::vector{false, true});
}

TEST_CASE("on Windows, a key press is a repeat only while its key is held")
{
    constexpr UINT keyOfZ = 0x2c, keyOfX = 0x2d;
    const ChosenKeyboard keyboard{"00000409"}; // US
    const AccentKeys accentKeys;
    KeyLog window;
    window.press(keyOfZ);
    window.press(keyOfX);
    CHECK(window.repeats == std::vector{false, true, false, true});
}

TEST_CASE("on Windows, the key left of Z is not the one beside ], also when both say the same")
{
    constexpr UINT besideBracket = 0x2b, leftOfZ = 0x56;
    const ChosenKeyboard keyboard{"00000409"}; // US
    const AccentKeys accentKeys;
    KeyLog window;
    window.press(besideBracket);
    window.press(leftOfZ);
    CHECK(window.codes == std::vector<int>{'\\', '\\', '\\', '\\'});
    CHECK(window.areBesideBracket == std::vector{true, true, false, false});
}
#endif
