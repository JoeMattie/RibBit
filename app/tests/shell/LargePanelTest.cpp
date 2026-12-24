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

namespace {
// Content with a row for the title, which holds a button and a field to type in.
struct ContentWithRow final : juce::Component, PanelTitleRow {
    ContentWithRow()
    {
        row.addAndMakeVisible(button);
        row.addAndMakeVisible(field);
    }
    juce::Component& titleRow() override { return row; }

    juce::Component row;
    juce::TextButton button{"Next"};
    juce::TextEditor field;
};

juce::Button& closeButtonOf(LargePanel& panel)
{
    auto* button = find<juce::TextButton>(panel, [](auto& candidate) { return candidate.getButtonText() == "Close"; });
    REQUIRE(button != nullptr);
    return *button;
}
} // namespace

TEST_CASE("content can put its own row between the title and the Close button")
{
    auto content = std::make_unique<ContentWithRow>();
    auto& row = content->row;
    LargePanel panel{"Test", std::move(content)};
    panel.setBounds(layout::areaBounds().largePanel);

    const auto& close = closeButtonOf(panel);
    CHECK(row.getParentComponent() == &panel);
    CHECK(row.isVisible());
    CHECK(row.getHeight() == look::size::touchTarget);
    CHECK(row.getY() == close.getY());
    CHECK(row.getRight() < close.getX());
    CHECK(row.getX() > 40); // The title stays readable.
    CHECK(row.getWidth() > 1000);
}

TEST_CASE("a panel looks the same with and without a row, apart from the row")
{
    auto plain = std::make_unique<juce::Component>();
    auto withRow = std::make_unique<ContentWithRow>();
    auto& plainContent = *plain;
    auto& contentWithRow = *withRow;
    LargePanel plainPanel{"Test", std::move(plain)};
    LargePanel panelWithRow{"Test", std::move(withRow)};
    for (auto* panel : {&plainPanel, &panelWithRow})
        panel->setBounds(layout::areaBounds().largePanel);

    CHECK(plainPanel.getNumChildComponents() == 2); // Only the content and the Close button.
    CHECK(plainContent.getBounds() == juce::Rectangle{8, 60, 1248, 172});
    CHECK(contentWithRow.getBounds() == plainContent.getBounds());
    CHECK(closeButtonOf(panelWithRow).getBounds() == closeButtonOf(plainPanel).getBounds());
}

TEST_CASE("a panel closes while its row has the focus")
{
    int timesClosed = 0;
    auto content = std::make_unique<ContentWithRow>();
    auto& focused = content->button;
    auto panel = std::make_unique<LargePanel>("Test", std::move(content));
    panel->onClose = [&] {
        ++timesClosed;
        panel.reset();
    };

    SUBCASE("with Escape")
    {
        // A window offers a key to what has the focus, then to its parents.
        juce::Component* component = &focused;
        while (component != nullptr && !component->keyPressed(escape))
            component = component->getParentComponent();
        CHECK(component == panel.get());
    }
    SUBCASE("with the button")
    {
        closeButtonOf(*panel).triggerClick();
    }
    deliverMessages();
    CHECK(timesClosed == 1);
    CHECK(panel == nullptr);
}
