#pragma once

#include "app.h"

#include <doctest/doctest.h>

#include <functional>

namespace iconsequence::test {

// Shows a list inside a component instead of in a window on the screen. For a line such as "Lily Echo (Delay)", what stands
// in brackets is enough.
class ListsInside final : public juce::LookAndFeel_V4 {
public:
    explicit ListsInside(juce::Component& component) : place(component) { setDefaultLookAndFeel(this); }
    ~ListsInside() override { setDefaultLookAndFeel(nullptr); }

    juce::Component* getParentComponentForMenuOptions(const juce::PopupMenu::Options&) override { return &place; }

    bool has(const juce::String& line)
    {
        return withLine(place, line, [](const juce::AccessibilityHandler&) { return true; });
    }

    void choose(const juce::String& line)
    {
        const bool isChosen = withLine(place, line, [](const juce::AccessibilityHandler& reader) {
            return reader.getActions().invoke(juce::AccessibilityActionType::press);
        });
        REQUIRE_MESSAGE(isChosen, "The list has no line ", line);
    }

private:
    using Use = std::function<bool(const juce::AccessibilityHandler&)>;

    static bool isNamed(const juce::String& title, const juce::String& line)
    {
        return title == line || title.endsWith(" (" + line + ")");
    }

    // False when no list has it.
    static bool withLine(juce::Component& parent, const juce::String& line, const Use& use)
    {
        for (auto* child : parent.getChildren()) {
            const auto reader = child->createAccessibilityHandler();
            if (reader->getRole() == juce::AccessibilityRole::menuItem && isNamed(reader->getTitle(), line))
                return use(*reader);
            if (withLine(*child, line, use))
                return true;
        }
        return false;
    }

    juce::Component& place;
};

} // namespace iconsequence::test
