#pragma once

#include "app.h"

#include <doctest/doctest.h>

#include <functional>

namespace iconsequence::test {

// Shows a list inside a component instead of in a window on the screen.
class ListsInside final : public juce::LookAndFeel_V4 {
public:
    explicit ListsInside(juce::Component& component) : place(component) { setDefaultLookAndFeel(this); }
    ~ListsInside() override { setDefaultLookAndFeel(nullptr); }

    juce::Component* getParentComponentForMenuOptions(const juce::PopupMenu::Options&) override { return &place; }

    void choose(const juce::String& line)
    {
        const std::function<bool(juce::Component&)> chooseIn = [&](juce::Component& parent) {
            for (auto* child : parent.getChildren()) {
                const auto reader = child->createAccessibilityHandler();
                if (reader->getRole() == juce::AccessibilityRole::menuItem && reader->getTitle() == line)
                    return reader->getActions().invoke(juce::AccessibilityActionType::press);
                if (chooseIn(*child))
                    return true;
            }
            return false;
        };
        REQUIRE_MESSAGE(chooseIn(place), "The list has no line ", line);
    }

private:
    juce::Component& place;
};

} // namespace iconsequence::test
