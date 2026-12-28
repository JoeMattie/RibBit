#pragma once

#include <optional>

namespace iconsequence {

// What stands on the computer's keyboard. A place has the name of the key that a US keyboard has there: 'Z' is the
// first letter of the lowest row on every keyboard, also on a German one, where it says Y. '`' is the key to the left
// of 1, and '~' is the same key with Shift. Each system has a small file for all of this: app_keyboard_mac.mm and
// app_keyboard_windows.cpp.

// The letter at a place of the keyboard that is in use now, without Shift except for '~'. 0 when the system does not
// say.
char32_t systemLetterAt(char place);

// Whether a key press that is just being handled comes from the number pad, although JUCE reports it like the key of
// the main block. Always false on a Mac, where JUCE has codes of its own for the number pad.
bool isFromNumberPad(int keyCode);

// Whether the key press that the system reports now comes from a key that has been held for a while, and not from a new
// press. Nothing when the system reports none, as in most tests. Windows tells only while an AccentKeys lives.
std::optional<bool> isRepeatOfHeldKey();

// The letter at a place of a keyboard that does not have to be in use, by the system's own name for it. For tests.
char32_t systemLetterAt(char place, const char* keyboard);

// Some keys wait for the next letter to put an accent on it, such as ^ at the place of [ on a French keyboard. The
// systems report them in another way than letters, and JUCE leaves them out. While one of these lives, those at the
// places that RibBit uses come like any other key.
class AccentKeys final {
public:
    AccentKeys();
    ~AccentKeys();
    AccentKeys(const AccentKeys&) = delete;
    AccentKeys& operator=(const AccentKeys&) = delete;

    // Whether they do at this window or view of the system. Not while somebody types a text there, which needs its
    // accents, and not in windows of the system.
    static bool countAt(const void* nativeHandle);

private:
    void* listener = nullptr; // Belongs to the system.
};

} // namespace iconsequence
