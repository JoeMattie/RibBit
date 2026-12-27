// Built only for the Mac. The key events are made up and stay inside this program.
#import <AppKit/AppKit.h> // First, because JUCE forbids some names that are in there.
#import <objc/runtime.h>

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

namespace {

constexpr unsigned short keyOfLeftBracket = 0x21; // The number that macOS has for this place.

/// Takes the place of the system where the app asks to see its events first, so that a test can bring them itself.
/// The system has no fixed order for several listeners, and a key that nobody uses would beep.
class CaughtListener {
public:
    using Listener = NSEvent* (^)(NSEvent*);

    CaughtListener()
    {
        adding.replaceWith(imp_implementationWithBlock(^id(id, NSEventMask events, Listener added) {
            CHECK(events == (NSEventMaskKeyDown | NSEventMaskKeyUp));
            CHECK(listener == nil);
            listener = [added copy];
            return name;
        }));
        removing.replaceWith(imp_implementationWithBlock(^(id, id removed) {
            CHECK(removed == name);
            [listener release];
            listener = nil;
        }));
    }
    CaughtListener(const CaughtListener&) = delete;
    CaughtListener& operator=(const CaughtListener&) = delete;

    bool isThere() const { return listener != nil; }
    NSEvent* pass(NSEvent* event) const
    {
        REQUIRE(isThere());
        return listener(event);
    }

private:
    /// A method of the system that is another one while this lives.
    struct Replaced {
        explicit Replaced(SEL name) : method(class_getClassMethod([NSEvent class], name)) {}
        ~Replaced() { imp_removeBlock(method_setImplementation(method, before)); }
        Replaced(const Replaced&) = delete;
        Replaced& operator=(const Replaced&) = delete;
        void replaceWith(IMP other) { before = method_setImplementation(method, other); }

        Method method;
        IMP before = nullptr;
    };

    NSString* const name = @"the listener";
    Listener listener = nil;
    Replaced adding{@selector(addLocalMonitorForEventsMatchingMask:handler:)};
    Replaced removing{@selector(removeMonitor:)};
};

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
        [window release];
        [view release];
    }
    SystemWindow(const SystemWindow&) = delete;
    SystemWindow& operator=(const SystemWindow&) = delete;

    /// The system reports a key with this text.
    NSEvent* event(NSEventType type, NSString* text, NSEventModifierFlags modifiers = 0) const
    {
        NSEvent* const made = [NSEvent keyEventWithType:type
                                               location:NSZeroPoint
                                          modifierFlags:modifiers
                                              timestamp:1
                                           windowNumber:window.windowNumber
                                                context:nil
                                             characters:text
                            charactersIgnoringModifiers:text
                                              isARepeat:NO
                                                keyCode:keyOfLeftBracket];
        REQUIRE(made.window == window);
        return made;
    }

    NSView* view = [[ViewThatTakesKeys alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)];
    NSWindow* window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 10, 10)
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
        const SystemWindow window{page};
        const auto letter = static_cast<juce::juce_wchar>(systemLetterAt('['));
        const auto twice = juce::String::charToString(letter) + "|" + juce::String::charToString(letter);

        CaughtListener system;
        const AccentKeys accentKeys;
        NSEvent* const down = system.pass(window.event(NSEventTypeKeyDown, @""));
        NSEvent* const up = system.pass(window.event(NSEventTypeKeyUp, @""));
        CHECK(textOf(down) == twice);
        CHECK(textOf(up) == twice);
        CHECK(textOf(system.pass(window.event(NSEventTypeKeyDown, @"x"))) == "x|x");
        CHECK(textOf(system.pass(window.event(NSEventTypeKeyDown, @"", NSEventModifierFlagOption))) == "|");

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
        const SystemWindow window{page};
        CaughtListener system;
        const AccentKeys accentKeys;
        CHECK(textOf(system.pass(window.event(NSEventTypeKeyDown, @""))) != "|");
        field.grabKeyboardFocus();
        REQUIRE(field.hasKeyboardFocus(false));
        CHECK(textOf(system.pass(window.event(NSEventTypeKeyDown, @""))) == "|");
    }
}

TEST_CASE("on a Mac, the app listens for accent keys no longer than its window lives")
{
    @autoreleasepool {
        CaughtListener system;
        {
            const AccentKeys accentKeys;
            CHECK(system.isThere());
        }
        CHECK_FALSE(system.isThere());
    }
}
