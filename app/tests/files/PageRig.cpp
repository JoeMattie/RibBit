#include "PageRig.h"

namespace iconsequence::test {

PageRig::PageRig(std::optional<AppFolders> otherFolders, const BrowsedDisk& browsed)
    : DeskRig(std::make_unique<juce::PropertySet>(), std::move(otherFolders), browsed)
{
    REQUIRE_FALSE(window.isVisible());
}

SongWindow& PageRig::openSongWindow()
{
    press(area(), "Song");
    REQUIRE(songWindow() != nullptr);
    return *songWindow();
}

juce::Button& PageRig::button(juce::Component& parent, const juce::String& text)
{
    juce::Button* found = nullptr;
    bool isFoundVisible = false; // Two lines for a name have the same buttons, and at least one of them is hidden.
    const std::function<void(juce::Component&, bool)> search = [&](juce::Component& component, bool isVisible) {
        for (auto* child : component.getChildren()) {
            const auto isChildVisible = isVisible && child->isVisible();
            if (auto* match = dynamic_cast<juce::Button*>(child);
                match != nullptr && match->getButtonText() == text && (isChildVisible || !isFoundVisible)) {
                found = match;
                isFoundVisible = isChildVisible;
            }
            search(*child, isChildVisible);
        }
    };
    search(parent, true);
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

juce::Point<int> placeInListUnder(const juce::String& answer, PageView& page, SongDesk& desk)
{
    desk.ask(questions::losesChangesByOpening("Bus", "Tram"), {});
    deliverMessages();
    auto& box = *partOf<QuestionBox>(page);
    auto& button = PageRig::button(box, answer);
    auto& list = *partOf<juce::ListBox>(*partOf<SongWindow>(page));
    const auto both = page.getLocalArea(&button, button.getLocalBounds())
                          .getIntersection(page.getLocalArea(&list, list.getLocalBounds()));
    // After a key, the page takes clicks at once. After any other answer, it would refuse them for a moment.
    page.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
    page.getPeer()->handleKeyUpOrDown(false);
    deliverMessages();
    REQUIRE(partOf<QuestionBox>(page) == nullptr);
    REQUIRE(both.getWidth() > 10);
    return both.getCentre();
}

} // namespace iconsequence::test
