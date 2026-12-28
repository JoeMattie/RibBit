// Built only for Windows: JUCE goes by the end of this file's name.
#include "keyboard/ComputerKeyboard.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <utility>

namespace iconsequence {

namespace {

// The numbers of the keys themselves, which are the same on every keyboard.
constexpr std::array<std::pair<char, UINT>, 35> scanCodes{{
    {'`', 0x29}, {'~', 0x29}, {'1', 0x02}, {'2', 0x03}, {'3', 0x04}, {'4', 0x05}, {'5', 0x06}, //
    {'Q', 0x10}, {'W', 0x11}, {'E', 0x12}, {'R', 0x13}, {'T', 0x14}, {'[', 0x1a}, {']', 0x1b}, //
    {'A', 0x1e}, {'S', 0x1f}, {'D', 0x20}, {'F', 0x21}, {'G', 0x22}, {'H', 0x23}, {'J', 0x24}, //
    {'K', 0x25}, {'L', 0x26}, {';', 0x27}, {'\\', 0x2b},                                       //
    {'Z', 0x2c}, {'X', 0x2d}, {'C', 0x2e}, {'V', 0x2f}, {'B', 0x30}, {'N', 0x31}, {'M', 0x32}, //
    {',', 0x33}, {'.', 0x34}, {'/', 0x35},
}};

char32_t letterWithShift(HKL keyboard, UINT virtualKey, UINT scanCode)
{
    constexpr BYTE isDown = 0x80;
    constexpr UINT forgetsAccents = 1u << 2; // Asking for ^ must not put it on the next letter.
    std::array<BYTE, 256> keysHeld{};
    keysHeld[VK_SHIFT] = isDown;
    std::array<WCHAR, 8> letters{};
    const int count = ToUnicodeEx(virtualKey, scanCode, keysHeld.data(), letters.data(),
                                  static_cast<int>(letters.size()), forgetsAccents, keyboard);
    const bool isLetter = count == 1 || count == -1; // -1 for one that waits for the next letter.
    return isLetter ? static_cast<char32_t>(letters[0]) : U'\0';
}

// JUCE asks Windows the same two questions when a key is pressed, so the answers fit together. With Shift, it still
// reports the letter without it.
char32_t letterOn(HKL keyboard, char place)
{
    const auto key = std::ranges::find(scanCodes, place, &std::pair<char, UINT>::first);
    if (keyboard == nullptr || key == scanCodes.end())
        return 0;
    const UINT virtualKey = MapVirtualKeyExW(key->second, MAPVK_VSC_TO_VK, keyboard);
    if (place == '~')
        return letterWithShift(keyboard, virtualKey, key->second);
    return LOWORD(MapVirtualKeyExW(virtualKey, MAPVK_VK_TO_CHAR, keyboard));
}

/// Or Windows would put the accent on what is typed next.
void forgetAccent()
{
    constexpr std::array<BYTE, 256> noKeysHeld{};
    std::array<WCHAR, 8> letters{};
    ToUnicode(VK_SPACE, MapVirtualKeyW(VK_SPACE, MAPVK_VK_TO_VSC), noKeysHeld.data(), letters.data(),
              static_cast<int>(letters.size()), 0);
}

struct LastKey {
    UINT scanCode;
    bool isRepeat;
};
std::optional<LastKey> lastKey; // Set by the hook below, on the thread that has the windows.

/// Sees every message just before the program gets it, and may change it.
LRESULT CALLBACK passKeyMessageOn(int code, WPARAM isTaken, LPARAM place)
{
    auto& message = *reinterpret_cast<MSG*>(place);
    if (code == HC_ACTION && isTaken == PM_REMOVE) {
        const UINT type = message.message;
        if (type == WM_KEYDOWN || type == WM_SYSKEYDOWN || type == WM_CHAR || type == WM_SYSCHAR ||
            type == WM_DEADCHAR) {
            const UINT flags = HIWORD(message.lParam);
            lastKey = {.scanCode = flags & (KF_EXTENDED | 0xffu), .isRepeat = (flags & KF_REPEAT) != 0};
        }
        if (type == WM_DEADCHAR) {
            const auto scanCode = static_cast<UINT>(HIWORD(message.lParam) & 0xff);
            const bool isUsed =
                std::ranges::find(scanCodes, scanCode, &std::pair<char, UINT>::second) != scanCodes.end();
            if (isUsed && AccentKeys::countAt(message.hwnd)) {
                forgetAccent();
                // From an accent, JUCE cannot find its key again to see that it is still held. So a repeat ends here.
                const bool isRepeat = (HIWORD(message.lParam) & KF_REPEAT) != 0;
                message.message = isRepeat ? WM_NULL : WM_CHAR; // JUCE makes a key press of a WM_CHAR.
            }
        }
    }
    return CallNextHookEx(nullptr, code, isTaken, place);
}

} // namespace

AccentKeys::AccentKeys()
    : listener(SetWindowsHookExW(WH_GETMESSAGE, passKeyMessageOn, nullptr, GetCurrentThreadId()))
{
}

AccentKeys::~AccentKeys()
{
    UnhookWindowsHookEx(static_cast<HHOOK>(listener));
    lastKey.reset();
}

std::optional<bool> isRepeatOfHeldKey()
{
    return lastKey ? std::optional{lastKey->isRepeat} : std::nullopt;
}

std::optional<bool> isFromPlace(char place)
{
    const auto key = std::ranges::find(scanCodes, place, &std::pair<char, UINT>::first);
    return lastKey ? std::optional{key != scanCodes.end() && key->second == lastKey->scanCode} : std::nullopt;
}

char32_t systemLetterAt(char place)
{
    constexpr DWORD thisThread = 0;
    return letterOn(GetKeyboardLayout(thisThread), place);
}

bool isFromNumberPad(int keyCode)
{
    // As of the message that is being handled. GetAsyncKeyState would miss a key that has gone up since.
    const auto isDown = [](int virtualKey) { return GetKeyState(virtualKey) < 0; };
    if (isDown(VkKeyScanW(static_cast<WCHAR>(keyCode)) & 0xff))
        return false;
    for (int onPad = VK_MULTIPLY; onPad <= VK_DIVIDE; ++onPad)
        if (isDown(onPad))
            return true;
    return false;
}

char32_t systemLetterAt(char place, const char* keyboard)
{
    std::array<HKL, 32> inUse{};
    GetKeyboardLayoutList(static_cast<int>(inUse.size()), inUse.data());
    const HKL loaded = LoadKeyboardLayoutA(keyboard, KLF_NOTELLSHELL);
    const char32_t letter = letterOn(loaded, place);
    if (std::ranges::find(inUse, loaded) == inUse.end())
        UnloadKeyboardLayout(loaded); // Or it would stay in the person's list of keyboards.
    return letter;
}

} // namespace iconsequence
