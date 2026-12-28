#include "EndedPress.h"

namespace iconsequence {

void EndedPresses::endAllOn(const juce::Component& button)
{
    std::erase_if(presses, [](const auto& press) { return !press.isHeld(); });
    for (const auto& source : juce::Desktop::getInstance().getMouseSources())
        if (source.isDragging() && source.getComponentUnderMouse() == &button)
            presses.push_back({source});
}

bool EndedPresses::isAnyHeld() const
{
    return std::ranges::any_of(presses, [](const auto& press) { return press.isHeld(); });
}

void EndedPresses::letGo(juce::Button& button, const juce::MouseInputSource& source)
{
    const auto isOfSource = [&source](const auto& press) { return press.source == source; };
    const auto ended = std::ranges::find_if(presses, isOfSource);
    const auto isEnded = ended != presses.end() && ended->isLatest();
    std::erase_if(presses, isOfSource);
    if (isEnded)
        button.setState(juce::Button::buttonNormal); // JUCE makes a click of it only if the button is down until then.
}

} // namespace iconsequence
