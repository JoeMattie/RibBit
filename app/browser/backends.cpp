#include <juce_gui_basics/juce_gui_basics.h>
#include <deque>

namespace juce {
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
extern "C" [[clang::export_name("dispatch")]] void dispatch()
{
    static bool dispatching = false;
    if (dispatching || pending.empty())
        return;
    const ScopedValueSetter<bool> guard(dispatching, true);
    auto now = std::exchange(pending, {});
    for (auto& message : now)
        message->messageCallback();
}
} // namespace juce
