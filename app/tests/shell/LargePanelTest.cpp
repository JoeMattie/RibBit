#include "../Messages.h"
#include "shell/LargePanel.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using test::deliverMessages;

namespace {
// Any part of a page, however deep, that is of this kind and passes the test.
template <typename Kind, typename Test>
Kind* find(juce::Component& parent, Test&& test)
{
    for (auto* child : parent.getChildren()) {
        if (auto* match = dynamic_cast<Kind*>(child); match != nullptr && test(*match))
            return match;
        if (auto* match = find<Kind>(*child, test))
            return match;
    }
    return nullptr;
}

struct App {
    AppModel model{std::make_unique<juce::PropertySet>()};
    std::unique_ptr<PageView> page = std::make_unique<PageView>(model);

    LargePanel* panel()
    {
        return find<LargePanel>(*page, [](LargePanel&) { return true; });
    }

    void click(const juce::String& buttonText)
    {
        auto* button = find<juce::TextButton>(
            *page, [&](juce::TextButton& candidate) { return candidate.getButtonText() == buttonText; });
        REQUIRE(button != nullptr);
        button->triggerClick();
        deliverMessages();
    }
};

const juce::KeyPress escape{juce::KeyPress::escapeKey};
} // namespace

TEST_CASE("Close and Escape both close a large panel")
{
    App app;
    app.click("Sound settings");
    REQUIRE(app.panel() != nullptr);

    SUBCASE("Close")
    {
        app.click("Close");
    }
    SUBCASE("Escape")
    {
        app.panel()->keyPressed(escape);
        deliverMessages();
    }
    CHECK(app.panel() == nullptr);
}

TEST_CASE("closing a panel does not close one that replaced it in the meantime")
{
    App app;
    app.click("Sound settings");
    app.panel()->keyPressed(escape); // Closes the panel, but only when messages are delivered.
    find<juce::TextButton>(*app.page, [](auto& button) { return button.getButtonText() == "About"; })->onClick();
    REQUIRE(app.panel()->getTitle() == "About");

    deliverMessages();
    REQUIRE(app.panel() != nullptr);
    CHECK(app.panel()->getTitle() == "About");
}

TEST_CASE("a page that goes away while its panel is closing is not touched again")
{
    // At the level of the panel, so that a late call is seen and not just a crash that may not happen.
    int timesClosed = 0;
    auto panel = std::make_unique<LargePanel>("Test", std::make_unique<juce::Component>());
    panel->onClose = [&] { ++timesClosed; };
    panel->keyPressed(escape);
    panel.reset();
    deliverMessages();
    CHECK(timesClosed == 0);

    App app;
    app.click("Sound settings");
    app.panel()->keyPressed(escape);
    app.page.reset();
    deliverMessages();
}
