// Only for Windows. Touches that Windows itself makes for tests go from the system through JUCE to the page, as those
// of a real touch screen do. The window has to be on the screen for that.

#include "../Messages.h"

#include <commctrl.h>

#include <map>
#include <memory>
#include <vector>

using namespace iconsequence;

namespace {

/// Writes down who goes down on it and up again. Movements count only once.
class Pad final : public juce::Component {
public:
    juce::StringArray heard;
    juce::Point<float> lastDown, lastUp;

private:
    void mouseDown(const juce::MouseEvent& event) override
    {
        lastDown = event.position;
        note("down", event);
    }
    void mouseDrag(const juce::MouseEvent& event) override { note("drag", event); }
    void mouseUp(const juce::MouseEvent& event) override
    {
        lastUp = event.position;
        note("up", event);
    }

    void note(const juce::String& what, const juce::MouseEvent& event)
    {
        const auto& source = event.source;
        const juce::String mouse = event.mods.isRightButtonDown() ? "right mouse" : "mouse";
        const auto who = source.isTouch() ? "finger " + juce::String(source.getIndex() + 1) : mouse;
        heard.addIfNotAlreadyThere(who + " " + what);
    }
};

/// The first finger is on the left half and the second one on the right half.
class ShownWindow {
public:
    ShownWindow()
    {
        auto content = std::make_unique<Pad>();
        content->setSize(400, 300);
        pad = content.get();
        window = std::make_unique<MainWindow>(std::move(content));
        window->setVisible(true);
        SetWindowPos(handle(), HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        SetWindowSubclass(handle(), rememberPointer, 2, 0);
        settle();
    }

    ~ShownWindow()
    {
        for (int finger = 1; finger <= 2; ++finger)
            lift(finger);
        RemoveWindowSubclass(handle(), rememberPointer, 2);
    }

    HWND handle() const { return static_cast<HWND>(window->getWindowHandle()); }

    /// Returns false when Windows makes no touches here.
    bool put(int finger)
    {
        static const bool works = InitializeTouchInjection(10, TOUCH_FEEDBACK_NONE) != 0;
        down[finger] = POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;
        const auto isThere = works && send();
        if (!isThere) {
            MESSAGE("Windows refuses finger ", finger, " with error ", error);
            down.clear();
        }
        settle();
        return isThere;
    }
    void lift(int finger)
    {
        if (!down.contains(finger))
            return;
        down[finger] = POINTER_FLAG_UP;
        send();
        down.erase(finger);
        settle();
    }

    /// Sends what a mouse sends, without touching the real one.
    void mouse(UINT message, WPARAM buttons)
    {
        SetMessageExtraInfo(0); // Or it can count as made from the touch before it.
        SendMessageW(handle(), message, buttons, MAKELPARAM(placeOf(1).x, placeOf(1).y + 20));
    }

    void settle()
    {
        for (int time = 0; time < 10; ++time) {
            if (!down.empty())
                send(); // Or Windows takes a finger away that says nothing.
            test::deliverMessages();
            Sleep(10);
        }
    }

    static inline WPARAM lastPointer = 0; ///< The last finger that came down, as Windows calls it.
    Pad* pad = nullptr;

private:
    static LRESULT CALLBACK rememberPointer(HWND window, UINT message, WPARAM first, LPARAM second, UINT_PTR, DWORD_PTR)
    {
        if (message == WM_POINTERDOWN)
            lastPointer = first;
        return DefSubclassProc(window, message, first, second);
    }

    POINT placeOf(int finger) const
    {
        RECT inside{};
        GetClientRect(handle(), &inside);
        return {(finger == 1 ? 1 : 3) * inside.right / 4, inside.bottom / 2};
    }

    bool send()
    {
        std::vector<POINTER_TOUCH_INFO> contacts;
        for (auto& [finger, flags] : down) {
            POINT place = placeOf(finger);
            ClientToScreen(handle(), &place);
            POINTER_TOUCH_INFO contact{};
            contact.pointerInfo.pointerType = PT_TOUCH;
            contact.pointerInfo.pointerId =
                static_cast<UINT32>(finger - 1); // Windows refused the second of two from 1 on.
            contact.pointerInfo.ptPixelLocation = place;
            contact.pointerInfo.pointerFlags = flags;
            contact.touchMask = TOUCH_MASK_CONTACTAREA;
            contact.rcContact = {place.x - 2, place.y - 2, place.x + 2, place.y + 2};
            contacts.push_back(contact);
            flags = POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;
        }
        const auto isSent = InjectTouchInput(static_cast<UINT32>(contacts.size()), contacts.data()) != 0;
        if (!isSent && error == 0)
            error = GetLastError();
        return isSent;
    }

    std::unique_ptr<MainWindow> window;
    std::map<int, POINTER_FLAGS> down; // What Windows hears next of each finger that is down.
    DWORD error = 0;                   // Of the first touch that Windows refused.
};

int pointersDown()
{
    return juce::Desktop::getInstance().getNumDraggingMouseSources();
}

/// A pen in the middle of the window.
class Pen {
public:
    explicit Pen(HWND windowBelow) : window(windowBelow) {}
    ~Pen()
    {
        if (device == nullptr)
            return;
        send(POINTER_FLAG_UP);
        DestroySyntheticPointerDevice(device);
    }

    /// Returns false when Windows makes no pen here.
    bool put()
    {
        constexpr auto held = POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;
        if (device == nullptr || !send(POINTER_FLAG_DOWN | held))
            return false;
        for (int time = 0; time < 10 && pointersDown() == 0; ++time)
            send(POINTER_FLAG_UPDATE | held);
        return true;
    }

private:
    bool send(POINTER_FLAGS flags)
    {
        RECT inside{};
        GetClientRect(window, &inside);
        POINT place{inside.right / 2, inside.bottom / 2};
        ClientToScreen(window, &place);
        POINTER_TYPE_INFO info{};
        info.type = PT_PEN;
        info.penInfo.pointerInfo.pointerType = PT_PEN;
        info.penInfo.pointerInfo.ptPixelLocation = place;
        info.penInfo.pointerInfo.pointerFlags = flags;
        const auto isSent = InjectSyntheticPointerInput(device, &info, 1) != 0;
        Sleep(10);
        test::deliverMessages();
        return isSent;
    }

    HWND window;
    HSYNTHETICPOINTERDEVICE device = CreateSyntheticPointerDevice(PT_PEN, 1, POINTER_FEEDBACK_NONE);
};

constexpr auto noTouches = "Not tested, because Windows makes no touches here.";

} // namespace

TEST_CASE("Windows sends every finger to the page, and each goes up alone")
{
    ShownWindow rig;
    if (!rig.put(1)) {
        MESSAGE(noTouches);
        return;
    }
    REQUIRE(rig.put(2));
    CHECK(rig.pad->heard.contains("finger 1 down"));
    CHECK(rig.pad->heard.contains("finger 2 down"));
    CHECK(pointersDown() == 2);
    rig.lift(1);
    CHECK(rig.pad->heard.contains("finger 1 up"));
    CHECK_FALSE(rig.pad->heard.contains("finger 2 up"));
    CHECK(pointersDown() == 1);
    rig.lift(2);
    CHECK(rig.pad->heard.contains("finger 2 up"));
    CHECK(pointersDown() == 0);
}

TEST_CASE("a finger that Windows takes away goes up at once, and the mouse works after it")
{
    ShownWindow rig;
    if (!rig.put(1)) {
        MESSAGE(noTouches);
        return;
    }
    REQUIRE(pointersDown() == 1);
    SendMessageW(rig.handle(), WM_POINTERCAPTURECHANGED, ShownWindow::lastPointer, 0);
    CHECK(rig.pad->heard.contains("finger 1 up"));
    CHECK(pointersDown() == 0);
    rig.mouse(WM_LBUTTONDOWN, MK_LBUTTON);
    CHECK(rig.pad->heard.contains("mouse down"));
    rig.mouse(WM_LBUTTONUP, 0);
    CHECK(rig.pad->heard.contains("mouse up"));
}

TEST_CASE("a pen that Windows takes away goes up where it was")
{
    ShownWindow rig;
    Pen pen{rig.handle()};
    if (!pen.put()) {
        MESSAGE(noTouches);
        return;
    }
    REQUIRE(pointersDown() == 1);
    SendMessageW(rig.handle(), WM_POINTERCAPTURECHANGED, ShownWindow::lastPointer, 0);
    CHECK(pointersDown() == 0);
    CHECK(rig.pad->lastUp.getDistanceFrom(rig.pad->lastDown) < 2.0f);
}

TEST_CASE("the mouse goes up also while a finger is down")
{
    ShownWindow rig;
    rig.mouse(WM_LBUTTONDOWN, MK_LBUTTON);
    REQUIRE(rig.pad->heard.contains("mouse down"));
    if (!rig.put(1)) {
        rig.mouse(WM_LBUTTONUP, 0);
        MESSAGE(noTouches);
        return;
    }
    CHECK_FALSE(rig.pad->heard.contains("mouse up"));
    rig.mouse(WM_LBUTTONUP, 0);
    CHECK(rig.pad->heard.contains("mouse up"));
    CHECK(pointersDown() == 1); // The finger.
    CHECK_FALSE(rig.pad->heard.contains("finger 1 up"));
}

TEST_CASE("the page hears the same of the mouse, however many fingers the window lets through")
{
    ShownWindow rig;
    const auto click = [&rig] {
        rig.pad->heard.clear();
        rig.mouse(WM_LBUTTONDOWN, MK_LBUTTON);
        rig.mouse(WM_LBUTTONUP, 0);
        rig.mouse(WM_RBUTTONDOWN, MK_RBUTTON);
        rig.mouse(WM_RBUTTONUP, 0);
        return rig.pad->heard.joinIntoString(", ");
    };
    auto* window = rig.pad->findParentComponentOfClass<MainWindow>();
    REQUIRE(window != nullptr);
    const auto withSeveral = click();
    window->setUsingWindowsMultiTouch(false);
    CHECK(click() == withSeveral);
    CHECK(withSeveral == "mouse down, mouse up, right mouse down, right mouse up");
}
