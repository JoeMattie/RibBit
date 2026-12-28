#include "LostReleases.h"

namespace iconsequence {

void releaseMouse(juce::ComponentPeer& window)
{
    const auto mouse = juce::Desktop::getInstance().getMainMouseSource();
    if (!mouse.isDragging())
        return;
    window.handleMouseEvent(mouse.getType(), window.globalToLocal(mouse.getRawScreenPosition()),
                            juce::ModifierKeys::getCurrentModifiers().withoutMouseButtons(),
                            juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                            juce::Time::currentTimeMillis());
}

#if !JUCE_WINDOWS
void catchLostReleases(void*) {}
#endif

} // namespace iconsequence
