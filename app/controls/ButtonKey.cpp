#include "ButtonKey.h"

namespace iconsequence {

bool isInReach(const juce::Component& part)
{
    const juce::Component* below = &part;
    for (const auto* parent = part.getParentComponent(); parent != nullptr; parent = below->getParentComponent()) {
        for (int index = parent->getNumChildComponents(); --index > parent->getIndexOfChildComponent(below);) {
            auto* above = parent->getChildComponent(index);
            const auto middle = above->getLocalPoint(&part, part.getLocalBounds().getCentre());
            const bool goesAway = dynamic_cast<const juce::TooltipWindow*>(above) != nullptr;
            if (above->isVisible() && !goesAway && above->getLocalBounds().contains(middle) &&
                above->hitTest(middle.x, middle.y))
                return false;
        }
        below = parent;
    }
    return true;
}

bool isTypingOrChoosing()
{
    const auto* text = dynamic_cast<const juce::TextInputTarget*>(juce::Component::getCurrentlyFocusedComponent());
    return (text != nullptr && text->isTextInputActive()) || juce::Component::getNumCurrentlyModalComponents() > 0;
}

} // namespace iconsequence
