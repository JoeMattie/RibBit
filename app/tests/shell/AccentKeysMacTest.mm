// Built only for the Mac. The key events are made up and stay inside this program.
#import <AppKit/AppKit.h> // First, because JUCE forbids some names that are in there.

#include "../HiddenWindow.h"
#include "../Messages.h"
#include "keyboard/ComputerKeyboard.h"

using namespace iconsequence;
using namespace iconsequence::test;

@interface ViewThatTakesKeys : NSView
@end
@implementation ViewThatTakesKeys
- (BOOL)acceptsFirstResponder
{
    return YES;
}
@end

/// Keeps a key event instead of using it. A key that nobody uses would beep.
@interface WindowThatKeepsKeys : NSWindow
@property(retain) NSEvent* last;
@end
@implementation WindowThatKeepsKeys
- (void)sendEvent:(NSEvent*)event
{
    if (event.type == NSEventTypeKeyDown || event.type == NSEventTypeKeyUp)
        self.last = event;
    else
        [super sendEvent:event];
}
@end

namespace {

constexpr unsigned short keyOfLeftBracket = 0x21; // The number that macOS has for this place.

/// A window of the system that is never shown, for the page of a test.
struct SystemWindow {
    explicit SystemWindow(HiddenWindow& page)
    {
        window.releasedWhenClosed = NO;
        window.contentView = view;
        [window makeFirstResponder:view];
        page.nativeHandle = view;
    }
    ~SystemWindow()
    {
        window.last = nil;
        [window release];
        [view release];
    }
    SystemWindow(const SystemWindow&) = delete;
    SystemWindow& operator=(const SystemWindow&) = delete;

    /// What the app gets when the system reports a key with this text.
    NSEvent* received(NSEventType type, NSString* text, NSEventModifierFlags modifiers = 0)
    {
        NSEvent* const sent = [NSEvent keyEventWithType:type
                                               location:NSZeroPoint
                                          modifierFlags:modifiers
                                              timestamp:1
                                           windowNumber:window.windowNumber
                                                context:nil
                                             characters:text
                            charactersIgnoringModifiers:text
                                              isARepeat:NO
                                                keyCode:keyOfLeftBracket];
        REQUIRE(sent.window == window);
        window.last = nil;
        [NSApp sendEvent:sent];
        REQUIRE(window.last != nil);
        return [[window.last retain] autorelease];
    }

    NSView* view = [[ViewThatTakesKeys alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)];
    WindowThatKeepsKeys* window =
        [[WindowThatKeepsKeys alloc] initWithContentRect:NSMakeRect(0, 0, 10, 10)
                                               styleMask:NSWindowStyleMaskBorderless
                                                 backing:NSBackingStoreBuffered
                                                   defer:NO];
};

juce::String textOf(NSEvent* event)
{
    return juce::String::fromUTF8(event.characters.UTF8String) + "|" +
           juce::String::fromUTF8(event.charactersIgnoringModifiers.UTF8String);
}

/// A real window of JUCE that is never shown.
struct KeyLog final : juce::Component {
    KeyLog()
    {
        setSize(100, 100);
        addToDesktop(0);
    }
    bool keyPressed(const juce::KeyPress& key) override
    {
        codes.push_back(key.getKeyCode());
        return true;
    }
    NSView* view() const { return static_cast<NSView*>(getWindowHandle()); }

    std::vector<int> codes;
};

} // namespace

TEST_CASE("on a Mac, an accent key comes like any other key, and goes up again")
{
    @autoreleasepool {
        juce::Component content;
        content.setSize(100, 100);
        HiddenWindow page{content};
        SystemWindow window{page};
        const auto letter = static_cast<juce::juce_wchar>(systemLetterAt('['));
        const auto twice = juce::String::charToString(letter) + "|" + juce::String::charToString(letter);

        CHECK(textOf(window.received(NSEventTypeKeyDown, @"")) == "|"); // What the app got without this.
        const AccentKeys accentKeys;
        NSEvent* const down = window.received(NSEventTypeKeyDown, @"");
        NSEvent* const up = window.received(NSEventTypeKeyUp, @"");
        CHECK(textOf(down) == twice);
        CHECK(textOf(up) == twice);
        CHECK(textOf(window.received(NSEventTypeKeyDown, @"x")) == "x|x");
        CHECK(textOf(window.received(NSEventTypeKeyDown, @"", NSEventModifierFlagOption)) == "|");

        KeyLog log;
        [log.view() keyDown:down];
        REQUIRE(log.codes.size() == 1);
        CHECK(juce::KeyPress::isKeyCurrentlyDown(log.codes.front()));
        [log.view() keyUp:up];
        CHECK_FALSE(juce::KeyPress::isKeyCurrentlyDown(log.codes.front()));
    }
}

TEST_CASE("on a Mac, an accent key goes on waiting for its letter while somebody types a text")
{
    @autoreleasepool {
        juce::TextEditor field;
        field.setSize(100, 100);
        HiddenWindow page{field};
        SystemWindow window{page};
        const AccentKeys accentKeys;
        CHECK(textOf(window.received(NSEventTypeKeyDown, @"")) != "|");
        field.grabKeyboardFocus();
        REQUIRE(field.hasKeyboardFocus(false));
        CHECK(textOf(window.received(NSEventTypeKeyDown, @"")) == "|");
    }
}
