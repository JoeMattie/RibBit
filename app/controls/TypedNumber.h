#pragma once

#include "../shell/RefusedClicks.h"
#include "RightClick.h"

namespace iconsequence {

/// A number that a click turns into a field. JUCE closes that field on any click beside it, but a click that the page
/// refuses must change nothing.
class TypedNumber final : public WithRightClick<juce::Label> {
public:
    TypedNumber() { setEditable(true); }

private:
    bool canModalEventBeSentToComponent(const juce::Component* target) override
    {
        return dynamic_cast<const RefusedClicks*>(target) != nullptr;
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TypedNumber)
};

} // namespace iconsequence
