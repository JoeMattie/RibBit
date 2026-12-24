#include "PageRig.h"

namespace iconsequence::test {

PageRig::PageRig(std::optional<AppFolders> otherFolders) : DeskRig(std::make_unique<juce::PropertySet>(), otherFolders)
{
    REQUIRE_FALSE(window.isVisible());
}

SongWindow& PageRig::openSongWindow()
{
    press(area(), "Song");
    REQUIRE(songWindow() != nullptr);
    return *songWindow();
}

juce::TextButton& PageRig::button(juce::Component& parent, const juce::String& text)
{
    juce::TextButton* found = nullptr;
    const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
        for (auto* child : component.getChildren()) {
            if (auto* match = dynamic_cast<juce::TextButton*>(child);
                match != nullptr && match->getButtonText() == text)
                found = match;
            search(*child);
        }
    };
    search(parent);
    REQUIRE_MESSAGE(found != nullptr, "No button is called ", text);
    return *found;
}

void PageRig::press(juce::Component& parent, const juce::String& text)
{
    auto& pressed = button(parent, text);
    REQUIRE_MESSAGE(pressed.isEnabled(), "Disabled: ", text);
    pressed.onClick();
    settle();
}

juce::String PageRig::shownTitle()
{
    for (auto* child : area().getChildren())
        if (child->getTitle().startsWith("Song title: "))
            return child->getTitle().fromFirstOccurrenceOf(": ", false, false);
    FAIL("The title is not there.");
    return {};
}

void PageRig::type(const juce::KeyPress& key)
{
    REQUIRE(juce::Component::getCurrentlyFocusedComponent() == nullptr);
    window.getPeer()->handleKeyPress(key);
    window.getPeer()->handleKeyUpOrDown(false);
    settle();
}

} // namespace iconsequence::test
