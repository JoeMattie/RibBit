#include <juce_gui_basics/juce_gui_basics.h>
#include <cstring>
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
extern "C" [[clang::export_name("screen")]] void screen(int w, int h)
{
    viewport = {0, 0, float(w), float(h)};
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
ComponentPeer* Component::createNewPeer(const DesktopWindowOptions&)
{
    __builtin_trap();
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
static String localClipboard;
void SystemClipboard::copyTextToClipboard(const String& s)
{
    localClipboard = s;
}
String SystemClipboard::getTextFromClipboard()
{
    return localClipboard;
}
bool KeyPress::isKeyCurrentlyDown(int)
{
    return false;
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
