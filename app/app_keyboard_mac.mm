// Built only for the Mac: JUCE goes by the end of this file's name.
#include "keyboard/ComputerKeyboard.h"

#import <AppKit/AppKit.h>
#include <Carbon/Carbon.h>

#include <algorithm>
#include <array>
#include <memory>
#include <type_traits>
#include <utility>

namespace iconsequence {

namespace {

struct Release {
    void operator()(CFTypeRef thing) const { CFRelease(thing); }
};
template <typename Ref>
using Owned = std::unique_ptr<std::remove_pointer_t<Ref>, Release>;

constexpr std::array<std::pair<char, int>, 22> keyCodes{{
    {'[', kVK_ANSI_LeftBracket}, {']', kVK_ANSI_RightBracket},                                                      //
    {'A', kVK_ANSI_A}, {'S', kVK_ANSI_S}, {'D', kVK_ANSI_D},     {'F', kVK_ANSI_F},      {'G', kVK_ANSI_G},         //
    {'H', kVK_ANSI_H}, {'J', kVK_ANSI_J}, {'K', kVK_ANSI_K},     {'L', kVK_ANSI_L},      {';', kVK_ANSI_Semicolon}, //
    {'Z', kVK_ANSI_Z}, {'X', kVK_ANSI_X}, {'C', kVK_ANSI_C},     {'V', kVK_ANSI_V},      {'B', kVK_ANSI_B},         //
    {'N', kVK_ANSI_N}, {'M', kVK_ANSI_M}, {',', kVK_ANSI_Comma}, {'.', kVK_ANSI_Period}, {'/', kVK_ANSI_Slash},
}};

char32_t letterOn(TISInputSourceRef keyboard, char place)
{
    const auto key = std::ranges::find(keyCodes, place, &std::pair<char, int>::first);
    if (keyboard == nullptr || key == keyCodes.end())
        return 0;
    const auto* layout = static_cast<CFDataRef>(TISGetInputSourceProperty(keyboard, kTISPropertyUnicodeKeyLayoutData));
    if (layout == nullptr)
        return 0;
    UInt32 deadKeys = 0;
    UniCharCount count = 0;
    std::array<UniChar, 4> letters{};
    const auto status =
        UCKeyTranslate(reinterpret_cast<const UCKeyboardLayout*>(CFDataGetBytePtr(layout)),
                       static_cast<UInt16>(key->second), kUCKeyActionDown, 0, LMGetKbdType(),
                       kUCKeyTranslateNoDeadKeysMask, &deadKeys, letters.size(), &count, letters.data());
    return status == noErr && count == 1 ? letters[0] : U'\0';
}

/// The event as it would be if the key did not wait for a letter, or the same event if it does not wait.
NSEvent* withoutWaiting(NSEvent* event)
{
    constexpr auto shortcuts = NSEventModifierFlagShift | NSEventModifierFlagControl | NSEventModifierFlagOption |
                               NSEventModifierFlagCommand;
    const bool waits = event.characters.length == 0 || event.charactersIgnoringModifiers.length == 0;
    const auto key = std::ranges::find(keyCodes, event.keyCode, &std::pair<char, int>::second);
    if (!waits || (event.modifierFlags & shortcuts) != 0 || key == keyCodes.end() ||
        !AccentKeys::countAt(event.window.firstResponder))
        return event;
    const auto letter = static_cast<UniChar>(systemLetterAt(key->first));
    if (letter == 0)
        return event;
    NSString* const text = [NSString stringWithCharacters:&letter length:1];
    return [NSEvent keyEventWithType:event.type
                            location:event.locationInWindow
                       modifierFlags:event.modifierFlags
                           timestamp:event.timestamp
                        windowNumber:event.windowNumber
                             context:nil
                          characters:text
         charactersIgnoringModifiers:text
                           isARepeat:event.isARepeat
                             keyCode:event.keyCode];
}

} // namespace

AccentKeys::AccentKeys()
    : listener([NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown | NSEventMaskKeyUp
                                                     handler:^(NSEvent* event) {
                                                         return withoutWaiting(event);
                                                     }])
{
}

AccentKeys::~AccentKeys()
{
    [NSEvent removeMonitor:static_cast<id>(listener)];
}

bool isRepeatOfHeldKey()
{
    NSEvent* const event = NSApp.currentEvent;
    if (event == nil || event.type != NSEventTypeKeyDown)
        return false;
    return event.isARepeat;
}

char32_t systemLetterAt(char place)
{
    const Owned<TISInputSourceRef> keyboard{TISCopyCurrentKeyboardLayoutInputSource()};
    return letterOn(keyboard.get(), place);
}

bool isFromNumberPad(int)
{
    return false;
}

char32_t systemLetterAt(char place, const char* keyboard)
{
    const Owned<CFStringRef> name{CFStringCreateWithCString(nullptr, keyboard, kCFStringEncodingUTF8)};
    const void* key = kTISPropertyInputSourceID;
    const void* value = name.get();
    const Owned<CFDictionaryRef> wanted{
        CFDictionaryCreate(nullptr, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks)};
    constexpr bool alsoThoseNotInUse = true;
    const Owned<CFArrayRef> found{TISCreateInputSourceList(wanted.get(), alsoThoseNotInUse)};
    if (found == nullptr || CFArrayGetCount(found.get()) == 0)
        return 0;
    return letterOn(static_cast<TISInputSourceRef>(const_cast<void*>(CFArrayGetValueAtIndex(found.get(), 0))), place);
}

} // namespace iconsequence
