#pragma once

#include "Rig.h"

namespace iconsequence::test {

/// Checks what every button needs: a name, a tooltip, room for a finger and its words, and a
/// place of its own.
inline void checkButtons(const juce::Component& area)
{
    juce::StringArray names;
    for (const auto* child : area.getChildren()) {
        if (!child->isVisible())
            continue;
        INFO(child->getTitle());
        CHECK(area.getLocalBounds().contains(child->getBounds()));
        for (const auto* other : area.getChildren())
            if (other != child && other->isVisible())
                CHECK_FALSE(child->getBounds().intersects(other->getBounds()));

        const auto* button = dynamic_cast<const juce::Button*>(child);
        if (!button)
            continue;
        CHECK(button->getTitle().isNotEmpty());
        CHECK_FALSE(names.contains(button->getTitle()));
        names.add(button->getTitle());
        CHECK(const_cast<juce::Button*>(button)->getTooltip().isNotEmpty());
        CHECK(button->getWidth() >= look::size::touchTarget);
        CHECK(button->getHeight() >= look::size::touchTarget);

        constexpr int margins = 6;
        const auto words = juce::GlyphArrangement::getStringWidthInt(look::font::label(), button->getButtonText());
        CHECK(words <= button->getWidth() - margins);
    }
}

} // namespace iconsequence::test
