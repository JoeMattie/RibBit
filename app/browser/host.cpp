#include <juce_gui_basics/juce_gui_basics.h>
#include <cstring>
#include <set>
extern "C" void _tzset_js(int* offset, int* daylight, char* standard, char* summer)
{
    *offset = *daylight = 0;
    std::strcpy(standard, "UTC");
    std::strcpy(summer, "UTC");
}
namespace juce {
this_will_fail_to_link_if_some_of_your_compile_units_are_built_in_release_mode::
    this_will_fail_to_link_if_some_of_your_compile_units_are_built_in_release_mode() noexcept
{
}
static Point<float> pointerPosition;
static Rectangle<float> viewport;
static void updateDisplays();
extern "C" [[clang::export_name("screen")]] void screen(int w, int h)
{
    viewport = {0, 0, float(w), float(h)};
    updateDisplays();
}
extern "C" [[clang::export_name("mouse")]] void mouse(float x, float y)
{
    pointerPosition = {x, y};
}
Point<float> MouseInputSource::getCurrentRawMousePosition()
{
    return pointerPosition;
}
void MouseInputSource::setRawMousePosition(Point<float> p)
{
    pointerPosition = p;
}
void Displays::findDisplays(const Desktop&)
{
    Display display{};
    display.isMain = true;
    display.logicalBounds = display.userBounds = viewport;
    display.scale = 1;
    display.dpi = 96;
    displays.add(display);
}
double Desktop::getDefaultMasterScale()
{
    return 1;
}
void Desktop::setScreenSaverEnabled(bool) {}
bool Desktop::canUseSemiTransparentWindows() noexcept
{
    return false;
}
bool Process::isForegroundProcess()
{
    return true;
}
bool WindowUtils::areThereAnyAlwaysOnTopWindows()
{
    return false;
}
bool needsPaint = true;
static ComponentPeer* canvasPeer;
static std::set<int> held;

class CanvasPeer final : public ComponentPeer {
public:
    CanvasPeer(Component& root, const DesktopWindowOptions& options)
        : ComponentPeer(root, options.getStyleFlags(), options.getAssociatedComponent()) {}
    ~CanvasPeer() override
    {
        if (canvasPeer == this)
            canvasPeer = nullptr;
    }

    void* getNativeHandle() const override { return &component; }
    void setVisible(bool value) override { visible = value; needsPaint = true; }
    void setTitle(const String&) override {}
    void setBounds(const Rectangle<int>& rect, bool full) override
    {
        bounds = rect;
        fullscreen = full;
        handleMovedOrResized();
        needsPaint = true;
    }
    Rectangle<int> getBounds() const override { return bounds; }
    Point<float> localToGlobal(Point<float> p) override { return p + bounds.getPosition().toFloat(); }
    Point<float> globalToLocal(Point<float> p) override { return p - bounds.getPosition().toFloat(); }
    void setMinimised(bool value) override { minimised = value; }
    bool isMinimised() const override { return minimised; }
    bool isShowing() const override { return visible && !minimised; }
    void setFullScreen(bool value) override { fullscreen = value; }
    bool isFullScreen() const override { return fullscreen; }
    void setIcon(const Image&) override {}
    bool contains(Point<int> p, bool) const override { return component.getLocalBounds().contains(p); }
    OptionalBorderSize getFrameSizeIfPresent() const override { return OptionalBorderSize(getFrameSize()); }
    BorderSize<int> getFrameSize() const override { return {}; }
    bool setAlwaysOnTop(bool) override { return false; }
    void toFront(bool focus) override { if (focus) grabFocus(); }
    void toBehind(ComponentPeer*) override {}
    bool isFocused() const override { return focused; }
    void grabFocus() override
    {
        if (!std::exchange(focused, true))
            handleFocusGain();
    }
    void blur()
    {
        if (std::exchange(focused, false))
            handleFocusLoss();
    }
    void repaint(const Rectangle<int>&) override { needsPaint = true; }
    void performAnyPendingRepaintsNow() override { needsPaint = true; }
    void setAlpha(float) override {}
    StringArray getAvailableRenderingEngines() override { return {"Software"}; }
    void textInputRequired(Point<int>, TextInputTarget&) override {}
    using ComponentPeer::forceDisplayUpdate;

private:
    Rectangle<int> bounds;
    bool visible = false, minimised = false, fullscreen = false, focused = false;
};

static void updateDisplays()
{
    if (canvasPeer)
        CanvasPeer::forceDisplayUpdate();
}

ComponentPeer* Component::createNewPeer(const DesktopWindowOptions& options)
{
    return new CanvasPeer(*this, options);
}

static void modifiers(int flags)
{
    const auto previous = ModifierKeys::currentModifiers.withoutMouseButtons();
    ModifierKeys::currentModifiers = ModifierKeys(flags);
    if (previous != ModifierKeys::currentModifiers.withoutMouseButtons())
        canvasPeer->handleModifierKeysChange();
}

extern "C" [[clang::export_name("pointer")]] void pointer(int phase, float x, float y, double ms, int flags)
{
    using Source = MouseInputSource;
    modifiers(flags | (phase == 0 || phase == 1 ? ModifierKeys::leftButtonModifier : 0));
    canvasPeer->handleMouseEvent(Source::InputSourceType::mouse, {x, y}, ModifierKeys::currentModifiers,
                                 Source::defaultPressure, Source::defaultOrientation, static_cast<int64>(ms));
}

extern "C" [[clang::export_name("wheel")]] void wheel(float x, float y, float dx, float dy, double ms, int flags,
                                                     int smooth)
{
    modifiers(flags);
    canvasPeer->handleMouseWheel(MouseInputSource::InputSourceType::mouse, {x, y}, static_cast<int64>(ms),
                                 {dx, dy, false, smooth != 0, false});
}

extern "C" [[clang::export_name("key")]] int key(int code, int text, int flags, int down)
{
    modifiers(flags | ModifierKeys::currentModifiers.withOnlyMouseButtons().getRawFlags());
    if (!code)
        return 0;
    if (down)
        held.insert(code);
    else
        held.erase(code);
    const bool used = canvasPeer->handleKeyUpOrDown(down != 0);
    return (down && canvasPeer->handleKeyPress(code, static_cast<juce_wchar>(text))) || used;
}

extern "C" [[clang::export_name("focus")]] void focus(int gain)
{
    if (gain) {
        canvasPeer->grabFocus();
        return;
    }
    modifiers(0);
    if (!held.empty()) {
        held.clear();
        canvasPeer->handleKeyUpOrDown(false);
    }
    static_cast<CanvasPeer*>(canvasPeer)->blur();
}
bool Thread::createNativeThread(Priority)
{
    return false;
}
void Thread::killThread()
{
    __builtin_trap();
}
void LookAndFeel::playAlertSound() {}
bool DragAndDropContainer::performExternalDragDropOfFiles(const StringArray&, bool, Component*, std::function<void()>)
{
    return false;
}

bool DragAndDropContainer::performExternalDragDropOfText(const String&, Component*, std::function<void()>)
{
    return false;
}

static String localClipboard;
void SystemClipboard::copyTextToClipboard(const String& s)
{
    localClipboard = s;
}
String SystemClipboard::getTextFromClipboard()
{
    return localClipboard;
}
bool KeyPress::isKeyCurrentlyDown(int code)
{
    return held.contains(code);
}
const int KeyPress::spaceKey = 32;
const int KeyPress::escapeKey = 27;
const int KeyPress::returnKey = 13;
const int KeyPress::tabKey = 9;
const int KeyPress::deleteKey = 127;
const int KeyPress::backspaceKey = 8;
const int KeyPress::insertKey = 65542;
const int KeyPress::upKey = 65543;
const int KeyPress::downKey = 65544;
const int KeyPress::leftKey = 65545;
const int KeyPress::rightKey = 65546;
const int KeyPress::pageUpKey = 65547;
const int KeyPress::pageDownKey = 65548;
const int KeyPress::homeKey = 65549;
const int KeyPress::endKey = 65550;
const int KeyPress::F1Key = 65551;
const int KeyPress::F2Key = 65552;
const int KeyPress::F3Key = 65553;
const int KeyPress::F4Key = 65554;
const int KeyPress::F5Key = 65555;
const int KeyPress::F6Key = 65556;
const int KeyPress::F7Key = 65557;
const int KeyPress::F8Key = 65558;
const int KeyPress::F9Key = 65559;
const int KeyPress::F10Key = 65560;
const int KeyPress::F11Key = 65561;
const int KeyPress::F12Key = 65562;
const int KeyPress::F13Key = 65563;
const int KeyPress::F14Key = 65564;
const int KeyPress::F15Key = 65565;
const int KeyPress::F16Key = 65566;
const int KeyPress::F17Key = 65567;
const int KeyPress::F18Key = 65568;
const int KeyPress::F19Key = 65569;
const int KeyPress::F20Key = 65570;
const int KeyPress::F21Key = 65571;
const int KeyPress::F22Key = 65572;
const int KeyPress::F23Key = 65573;
const int KeyPress::F24Key = 65574;
const int KeyPress::F25Key = 65575;
const int KeyPress::F26Key = 65576;
const int KeyPress::F27Key = 65577;
const int KeyPress::F28Key = 65578;
const int KeyPress::F29Key = 65579;
const int KeyPress::F30Key = 65580;
const int KeyPress::F31Key = 65581;
const int KeyPress::F32Key = 65582;
const int KeyPress::F33Key = 65583;
const int KeyPress::F34Key = 65584;
const int KeyPress::F35Key = 65585;
const int KeyPress::numberPad0 = 65586;
const int KeyPress::numberPad1 = 65587;
const int KeyPress::numberPad2 = 65588;
const int KeyPress::numberPad3 = 65589;
const int KeyPress::numberPad4 = 65590;
const int KeyPress::numberPad5 = 65591;
const int KeyPress::numberPad6 = 65592;
const int KeyPress::numberPad7 = 65593;
const int KeyPress::numberPad8 = 65594;
const int KeyPress::numberPad9 = 65595;
const int KeyPress::numberPadAdd = 65596;
const int KeyPress::numberPadSubtract = 65597;
const int KeyPress::numberPadMultiply = 65598;
const int KeyPress::numberPadDivide = 65599;
const int KeyPress::numberPadSeparator = 65600;
const int KeyPress::numberPadDecimalPoint = 65601;
const int KeyPress::numberPadEquals = 65602;
const int KeyPress::numberPadDelete = 65603;
const int KeyPress::playKey = 65604;
const int KeyPress::stopKey = 65605;
const int KeyPress::fastForwardKey = 65606;
const int KeyPress::rewindKey = 65607;
} // namespace juce
namespace juce {
bool URL::launchInDefaultBrowser() const
{
    return false;
}
void File::revealToUser() const
{
    __builtin_trap();
}
} // namespace juce
#include <juce_core/network/juce_IPAddress.cpp>
void juce::IPAddress::findAllAddresses(Array<IPAddress>&, bool) {}


void attachPeer(juce::Component& root)
{
    root.addToDesktop(0);
    juce::canvasPeer = root.getPeer();
    root.setVisible(true);
}
