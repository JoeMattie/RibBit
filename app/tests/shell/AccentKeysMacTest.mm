// Built only for the Mac. The key events are made up and stay inside this program.
#import <AppKit/AppKit.h> // First, because JUCE forbids some names that are in there.
#import <objc/runtime.h>

#include "../HiddenWindow.h"
#include "../Messages.h"
#include "../controls/Rig.h"
#include "../files/PageRig.h"
#include "keyboard/ComputerKeyboard.h"
#include "shell/LargePanel.h"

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

// The numbers that macOS has for these places.
constexpr unsigned short keyOfLeftBracket = 0x21;
constexpr unsigned short keyOfBackslash = 0x2a;
constexpr unsigned short keyOfGrave = 0x32; // Left of Z on a European keyboard.
constexpr unsigned short keyOfX = 0x07;
constexpr unsigned short keyOfTab = 0x30;
constexpr unsigned short keyOfSpace = 0x31;
constexpr unsigned short keyOfEscape = 0x35;
constexpr unsigned short keyOfCmd = 0x37;
constexpr unsigned short keyOfShift = 0x38;

/// A method of the system that is another one while this lives.
struct Replaced {
    explicit Replaced(Method methodOfSystem) : method(methodOfSystem) {}
    ~Replaced() { imp_removeBlock(method_setImplementation(method, before)); }
    Replaced(const Replaced&) = delete;
    Replaced& operator=(const Replaced&) = delete;
    void replaceWith(IMP other) { before = method_setImplementation(method, other); }

    Method method;
    IMP before = nullptr;
};

/// The event that the system says the app is handling now.
struct CurrentEvent {
    CurrentEvent()
    {
        asking.replaceWith(imp_implementationWithBlock(^(id) {
            return event;
        }));
    }
    CurrentEvent(const CurrentEvent&) = delete;
    CurrentEvent& operator=(const CurrentEvent&) = delete;

    NSEvent* event = nil;

private:
    Replaced asking{class_getInstanceMethod([NSApplication class], @selector(currentEvent))};
};

NSEvent* keyEvent(NSEventType type, unsigned short key, NSString* text, NSEventModifierFlags modifiers = 0,
                  bool isRepeat = false)
{
    static NSTimeInterval time = 1; // JUCE takes two events of the same time for one.
    return [NSEvent keyEventWithType:type
                            location:NSZeroPoint
                       modifierFlags:modifiers
                           timestamp:++time
                        windowNumber:0
                             context:nil
                          characters:text
         charactersIgnoringModifiers:text
                           isARepeat:isRepeat
                             keyCode:key];
}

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
    NSString* const name = @"the listener";
    Listener listener = nil;
    Replaced adding{class_getClassMethod([NSEvent class], @selector(addLocalMonitorForEventsMatchingMask:handler:))};
    Replaced removing{class_getClassMethod([NSEvent class], @selector(removeMonitor:))};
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

/// The whole page in a real window of JUCE that is never shown.
struct PageInWindow {
    struct Window final : juce::Component {
        bool keyPressed(const juce::KeyPress&) override { return true; } // Or a key that nothing uses would beep.
    };

    explicit PageInWindow(AppModel& model) : page(model)
    {
        window.addAndMakeVisible(page);
        window.setSize(page.getWidth(), page.getHeight());
        window.addToDesktop(0);
    }
    NSView* view() const { return static_cast<NSView*>(window.getWindowHandle()); }

    PageView page;
    Window window;
};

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

TEST_CASE("on a Mac, the main window listens for accent keys")
{
    @autoreleasepool {
        CaughtListener system;
        {
            const MainWindow window{std::make_unique<juce::Component>()};
            CHECK(system.isThere());
        }
        CHECK_FALSE(system.isThere());
    }
}

TEST_CASE("on a Mac, a key press is a repeat only when the system says so about the key press of this moment")
{
    @autoreleasepool {
        CurrentEvent now;
        CHECK_FALSE(isRepeatOfHeldKey().has_value());
        NSEvent* const move = [NSEvent mouseEventWithType:NSEventTypeMouseMoved
                                                 location:NSZeroPoint
                                            modifierFlags:0
                                                timestamp:1
                                             windowNumber:0
                                                  context:nil
                                              eventNumber:0
                                               clickCount:0
                                                 pressure:0];
        for (NSEvent* const other :
             {move, keyEvent(NSEventTypeFlagsChanged, keyOfCmd, @"", NSEventModifierFlagCommand),
              keyEvent(NSEventTypeKeyUp, keyOfX, @"x")}) {
            now.event = other;
            CHECK_FALSE(isRepeatOfHeldKey().has_value());
        }
        for (const bool isRepeat : {false, true}) {
            now.event = keyEvent(NSEventTypeKeyDown, keyOfX, @"x", 0, isRepeat);
            CHECK(isRepeatOfHeldKey() == std::optional{isRepeat});
        }
    }
}

TEST_CASE("on a Mac, the key left of Z is not the one beside ], also when both say the same")
{
    @autoreleasepool {
        CurrentEvent now;
        CHECK_FALSE(isFromPlace('\\').has_value());
        now.event = keyEvent(NSEventTypeKeyDown, keyOfBackslash, @"\\");
        CHECK(isFromPlace('\\') == std::optional{true});
        now.event = keyEvent(NSEventTypeKeyDown, keyOfGrave, @"\\");
        CHECK(isFromPlace('\\') == std::optional{false});
        now.event = keyEvent(NSEventTypeKeyUp, keyOfBackslash, @"\\");
        CHECK_FALSE(isFromPlace('\\').has_value());
    }
}

TEST_CASE("on a Mac, the window uses up the repeats that nothing else uses, or they would beep")
{
    @autoreleasepool {
        CurrentEvent now;
        MainWindow window{std::make_unique<juce::Component>()};
        for (const bool isRepeat : {false, true}) {
            now.event = keyEvent(NSEventTypeKeyDown, keyOfX, @"x", 0, isRepeat);
            CHECK(window.keyPressed(juce::KeyPress{'x'}) == isRepeat);
        }
        now.event = keyEvent(NSEventTypeKeyDown, keyOfTab, @"\t", 0, true);
        CHECK_FALSE(window.keyPressed(juce::KeyPress{juce::KeyPress::tabKey}));
        now.event = keyEvent(NSEventTypeKeyDown, keyOfTab, @"\t", NSEventModifierFlagShift, true);
        CHECK_FALSE(window.keyPressed(juce::KeyPress{juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0}));
    }
}

TEST_CASE("on a Mac, a key that repeats after Cmd or Shift has gone up or was tapped does nothing until its next press")
{
    struct Key {
        unsigned short code;
        NSString* text;
        NSEventModifierFlags flag = 0;
    };
    const auto modifiersBefore = juce::ModifierKeys::currentModifiers;
    @autoreleasepool {
        for (const bool isComputerOn : {true, false})
            for (const Key& key : {Key{keyOfX, @"x"}, Key{keyOfSpace, @" "}})
                for (const Key& modifier :
                     {Key{keyOfCmd, @"", NSEventModifierFlagCommand}, Key{keyOfShift, @"", NSEventModifierFlagShift}}) {
                    CAPTURE(isComputerOn);
                    CAPTURE(key.code);
                    CAPTURE(modifier.code);
                    Rig rig;
                    rig.app.toggles.setComputerKeysPlayNotes(isComputerOn);
                    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
                    PageInWindow page{rig.model};
                    CurrentEvent now;
                    const auto change = [&](NSEventModifierFlags flags) {
                        now.event = keyEvent(NSEventTypeFlagsChanged, modifier.code, @"", flags);
                        [page.view() flagsChanged:now.event];
                    };
                    const auto press = [&](NSEventModifierFlags flags, bool isRepeat) {
                        now.event = keyEvent(NSEventTypeKeyDown, key.code, key.text, flags, isRepeat);
                        [page.view() keyDown:now.event];
                    };
                    const auto letGo = [&] {
                        now.event = keyEvent(NSEventTypeKeyUp, key.code, key.text);
                        [page.view() keyUp:now.event];
                    };
                    const Song atStart = rig.app.editor.song();
                    const auto isAtRest = [&] {
                        return rig.app.editor.song() == atStart && !rig.app.workspace.isPlaying();
                    };

                    change(modifier.flag);
                    press(modifier.flag, false);
                    press(modifier.flag, true);
                    change(0);
                    for (int time = 0; time < 3; ++time)
                        press(0, true);
                    CHECK(isAtRest());

                    letGo();
                    press(0, false);
                    CHECK(isAtRest() == (key.code == keyOfX && !isComputerOn));

                    const bool isPlaying = rig.app.workspace.isPlaying();
                    change(modifier.flag); // A tap, while the key is held.
                    press(modifier.flag, true);
                    change(0);
                    for (int time = 0; time < 3; ++time)
                        press(0, true);
                    CHECK(rig.app.workspace.isPlaying() == isPlaying);
                    CHECK(rig.noteAt(0, 1) == nullptr);
                    letGo();
                }
    }
    juce::ModifierKeys::currentModifiers = modifiersBefore;
}

TEST_CASE("on a Mac, an Escape that is held ends or opens one thing, and none if it went down in a window of the system")
{
    @autoreleasepool {
        for (const bool pageHasPress : {true, false}) {
            CAPTURE(pageHasPress);
            Rig rig;
            PageInWindow page{rig.model};
            CurrentEvent now;
            const auto press = [&](bool isRepeat) {
                now.event = keyEvent(NSEventTypeKeyDown, keyOfEscape, @"\x1b", 0, isRepeat);
                [page.view() keyDown:now.event];
                deliverMessages();
            };
            const auto hold = [&] {
                for (int time = 0; time < 3; ++time)
                    press(true);
            };
            const auto letGo = [&] {
                now.event = keyEvent(NSEventTypeKeyUp, keyOfEscape, @"\x1b");
                [page.view() keyUp:now.event];
            };
            const auto isOpen = [&] { return partOf<LargePanel>(page.page) != nullptr; };
            const auto isSongOpen = [&] { return partOf<SongWindow>(page.page) != nullptr; };

            if (pageHasPress) {
                find<juce::Button>(page.page, "Mixer").onClick();
                REQUIRE(isOpen());
                press(false);
            }
            hold();
            CHECK_FALSE(isOpen());
            letGo();

            press(false);
            CHECK(isSongOpen());
            hold();
            CHECK(isSongOpen());
            letGo();

            press(false);
            CHECK_FALSE(isOpen());
            hold();
            CHECK_FALSE(isOpen());
            letGo();
        }
    }
}

TEST_CASE("holding Tab keeps moving after the step between Group and the Pattern Grid edits")
{
    @autoreleasepool {
        for (const bool backwards : {false, true}) {
            CAPTURE(backwards);
            Rig rig;
            PageView page{rig.model};
            HiddenWindow window{page};
            CurrentEvent now;
            auto& group = find(page, "Group");
            auto& first = find(page, "New");
            group.grabKeyboardFocus();
            if (backwards) {
                window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::tabKey});
                window.getPeer()->handleKeyUpOrDown(false);
                REQUIRE(first.hasKeyboardFocus(false));
            }
            const juce::KeyPress tab{juce::KeyPress::tabKey, backwards ? juce::ModifierKeys::shiftModifier : 0, 0};
            const NSEventModifierFlags flags = backwards ? NSEventModifierFlagShift : 0;
            const auto press = [&](bool repeat) {
                now.event = keyEvent(NSEventTypeKeyDown, keyOfTab, @"\t", flags, repeat);
                window.getPeer()->handleKeyPress(tab);
                deliverMessages();
            };
            press(false);
            auto& reached = backwards ? group : first;
            REQUIRE(reached.hasKeyboardFocus(false));
            press(true);
            CHECK_FALSE(reached.hasKeyboardFocus(false));
            CHECK(page.hasKeyboardFocus(true));
            window.getPeer()->handleKeyUpOrDown(false);
        }
    }
}
