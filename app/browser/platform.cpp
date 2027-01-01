#define JUCE_CORE_INCLUDE_NATIVE_HEADERS 1
#include <juce_gui_basics/juce_gui_basics.h>
namespace juce {
struct Desktop::NativeDarkModeChangeDetectorImpl {};
class MouseCursor::PlatformSpecificHandle {
public:
    template <class T>
    explicit PlatformSpecificHandle(const T&)
    {
    }
    static void showInWindow(PlatformSpecificHandle*, ComponentPeer*) {}
};
} // namespace juce
#undef JUCE_GUI_BASICS_H_INCLUDED
#include <juce_gui_basics/juce_gui_basics.cpp>
auto juce::Desktop::createNativeDarkModeChangeDetectorImpl() -> std::unique_ptr<NativeDarkModeChangeDetectorImpl>
{
    return {};
}

// A single browser pointer is forwarded as the primary mouse.
bool juce::detail::MouseInputSourceList::canUseTouch() const
{
    return false;
}
