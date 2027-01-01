#include <juce_gui_basics/juce_gui_basics.h>
#include <deque>

void refreshDesktop();

namespace juce {
extern bool needsPaint;
ImagePixelData::Ptr NativeImageType::create(Image::PixelFormat format, int w, int h, bool clear) const
{
    return SoftwareImageType{}.create(format, w, h, clear);
}

static std::deque<MessageManager::MessageBase::Ptr> pending;
void MessageManager::doPlatformSpecificInitialisation() {}
void MessageManager::doPlatformSpecificShutdown()
{
    pending.clear();
}
bool MessageManager::postMessageToSystemQueue(MessageBase* message)
{
    pending.emplace_back(message);
    return true;
}
extern "C" [[clang::export_name("dispatch")]] int dispatch()
{
    static bool dispatching = false;
    if (dispatching)
        return 0;
    const ScopedValueSetter<bool> guard(dispatching, true);
    if (!pending.empty()) {
        auto now = std::exchange(pending, {});
        for (auto& message : now)
            message->messageCallback();
    }
    Timer::callPendingTimersSynchronously();
    refreshDesktop();
    return std::exchange(needsPaint, false);
}
} // namespace juce
