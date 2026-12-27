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
constexpr std::array<std::pair<char, UINT>, 22> scanCodes{{
    {'[', 0x1a}, {']', 0x1b},                                                                  //
    {'A', 0x1e}, {'S', 0x1f}, {'D', 0x20}, {'F', 0x21}, {'G', 0x22}, {'H', 0x23}, {'J', 0x24}, //
    {'K', 0x25}, {'L', 0x26}, {';', 0x27},                                                     //
    {'Z', 0x2c}, {'X', 0x2d}, {'C', 0x2e}, {'V', 0x2f}, {'B', 0x30}, {'N', 0x31}, {'M', 0x32}, //
    {',', 0x33}, {'.', 0x34}, {'/', 0x35},
}};

// JUCE asks Windows the same two questions when a key is pressed, so the answers fit together.
char32_t letterOn(HKL keyboard, char place)
{
    const auto key = std::ranges::find(scanCodes, place, &std::pair<char, UINT>::first);
    if (keyboard == nullptr || key == scanCodes.end())
        return 0;
    const UINT virtualKey = MapVirtualKeyExW(key->second, MAPVK_VSC_TO_VK, keyboard);
    return LOWORD(MapVirtualKeyExW(virtualKey, MAPVK_VK_TO_CHAR, keyboard));
}

} // namespace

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
