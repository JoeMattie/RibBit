#pragma once

namespace iconsequence {

// What stands on the computer's keyboard. A place has the name of the key that a US keyboard has there: 'Z' is the
// first letter of the lowest row on every keyboard, also on a German one, where it says Y. Each system has a small
// file for these two: app_keyboard_mac.cpp and app_keyboard_windows.cpp.

// The letter at a place of the keyboard that is in use now, without Shift. 0 when the system does not say.
char32_t systemLetterAt(char place);

// Whether a key press that is just being handled comes from the number pad, although JUCE reports it like the key of
// the main block. Always false on a Mac, where JUCE has codes of its own for the number pad.
bool isFromNumberPad(int keyCode);

// The letter at a place of a keyboard that does not have to be in use, by the system's own name for it. For tests.
char32_t systemLetterAt(char place, const char* keyboard);

} // namespace iconsequence
