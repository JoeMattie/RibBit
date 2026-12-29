#include "../Messages.h"
#include "shell/LargePanel.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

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

    juce::Button& button(const juce::String& text)
    {
        auto* found =
            find<juce::Button>(*page, [&](juce::Button& candidate) { return candidate.getButtonText() == text; });
        REQUIRE(found != nullptr);
        return *found;
    }

    void click(const juce::String& buttonText)
    {
        button(buttonText).triggerClick();
        deliverMessages();
    }

    void openFromOptions(const juce::String& panelTitle)
    {
        click("Options");
        click(panelTitle);
    }
};

const juce::KeyPress escape{juce::KeyPress::escapeKey};
} // namespace

TEST_CASE("Close and Escape both close a large panel")
{
    App app;
    app.openFromOptions("Settings");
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
    app.openFromOptions("Settings");
    app.button("Options").onClick();
    app.panel()->keyPressed(escape); // Closes the panel, but only when messages are delivered.
    app.button("About").onClick();
    REQUIRE(app.panel()->getTitle() == "About");

    deliverMessages();
    REQUIRE(app.panel() != nullptr);
    CHECK(app.panel()->getTitle() == "About");
}

TEST_CASE("whatever opens over the page ends Clone and Select in the grid")
{
    using Content = std::unique_ptr<juce::Component>;
    struct Opening {
        std::string name;
        std::function<void(PanelHost&, App&, Content)> open;
    };
    const std::vector<Opening> openings{
        {"a panel", [](auto& host, auto&, Content part) { host.openPanel("Test", std::move(part)); }},
        {"a window", [](auto& host, auto&, Content part) { host.openWindow("Test", std::move(part)); }},
        {"a drawer",
         [](auto& host, auto& app, Content part) { host.openDrawer(app.button("Options"), std::move(part)); }},
        {"a question", [](auto& host, auto&, Content part) { host.showQuestion(std::move(part)); }},
        {"progress", [](auto& host, auto&, Content part) { host.showProgress(std::move(part)); }}};
    for (const auto& opening : openings) {
        CAPTURE(opening.name);
        App app;
        PanelHost* host = nullptr;
        for (auto* child : app.page->getChildren())
            if (auto* match = dynamic_cast<PanelHost*>(child))
                host = match;
        REQUIRE(host != nullptr);
        auto& workspace = app.model.contextWith(*host).workspace;
        workspace.enterNote(Pitch{60});
        workspace.selectAll();
        for (const auto press : {&Workspace::pressClone, &Workspace::pressSelect}) {
            (workspace.*press)();
            REQUIRE(workspace.isHalfDone());
            opening.open(*host, app, std::make_unique<juce::Component>());
            CHECK_FALSE(workspace.isHalfDone());
        }
    }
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
    app.openFromOptions("Settings");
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

TEST_CASE("content can put its own row in place of the title, beside the Close button")
{
    auto content = std::make_unique<ContentWithRow>();
    auto& row = content->row;
    LargePanel panel{"Test", std::move(content)};
    panel.place(layout::areaBounds().panelTitle, layout::areaBounds().largePanel);

    const auto& close = closeButtonOf(panel);
    CHECK(row.getParentComponent() == &panel);
    CHECK(row.isVisible());
    CHECK(row.getHeight() == look::size::touchTarget);
    CHECK(row.getY() == close.getY());
    CHECK(row.getRight() < close.getX());
    CHECK(row.getX() == look::size::gap);
    CHECK(row.getWidth() == 1063);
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
        panel->place(layout::areaBounds().panelTitle, layout::areaBounds().largePanel);

    CHECK(plainPanel.getNumChildComponents() == 2); // Only the content and the Close button.
    CHECK(plainContent.getBounds() == juce::Rectangle{8, 60, 1248, 169});
    CHECK(contentWithRow.getBounds() == plainContent.getBounds());
    CHECK(closeButtonOf(panelWithRow).getBounds() == closeButtonOf(plainPanel).getBounds());
}

TEST_CASE("the part beside a narrow title belongs to what is behind it")
{
    LargePanel panel{"Test", std::make_unique<juce::Component>()};
    const auto areas = layout::areaBounds();
    panel.place(areas.panelTitle, areas.largePanel);
    CHECK(panel.getBounds() == areas.panelTitle.getUnion(areas.largePanel));

    const auto isPartOfPanel = [&](juce::Point<int> onPage) {
        const auto point = onPage - panel.getPosition();
        return panel.hitTest(point.x, point.y);
    };
    CHECK(isPartOfPanel(areas.panelTitle.getCentre()));
    CHECK(isPartOfPanel(areas.largePanel.getCentre()));
    CHECK(isPartOfPanel(areas.largePanel.getTopRight().translated(-1, 0)));
    CHECK_FALSE(isPartOfPanel({areas.panelTitle.getRight(), areas.panelTitle.getCentreY()}));
}

TEST_CASE("content without a title has the whole panel, and Escape closes it")
{
    struct Plain final : juce::Component, PanelWithoutTitle {};
    auto content = std::make_unique<Plain>();
    auto& inside = *content;
    LargePanel panel{"Test", std::move(content)};
    int timesClosed = 0;
    panel.onClose = [&] { ++timesClosed; };
    panel.place(layout::areaBounds().panelTitle, layout::areaBounds().largePanel);

    CHECK(panel.getBounds() == layout::areaBounds().largePanel);
    CHECK(panel.getNumChildComponents() == 1); // No Close button.
    CHECK(inside.getBounds() == juce::Rectangle{8, 6, 1248, 165});
    CHECK(panel.getTitle() == "Test"); // For screen readers.
    panel.keyPressed(escape);
    deliverMessages();
    CHECK(timesClosed == 1);
}

TEST_CASE("content without a title can have a row over the controls, and what is beside it stays in reach")
{
    struct WithRow final : juce::Component, PanelWithoutTitle, PanelOverLowerRow {
        juce::Component& rowOverControls() override { return row; }
        juce::Component row;
    };
    auto content = std::make_unique<WithRow>();
    auto& inside = *content;
    LargePanel panel{"Test", std::move(content)};
    const auto areas = layout::areaBounds();
    panel.place(areas.panelTitle, areas.largePanel, {}, areas.panelRow);
    const auto onPage = [&panel](const juce::Component& part) { return part.getBounds() + panel.getPosition(); };

    CHECK(panel.rowOverControls() == &inside.row);
    CHECK(onPage(inside.row) == juce::Rectangle{16, 567, 799, look::size::touchTarget});
    CHECK(onPage(inside).getY() == areas.largePanel.getY() + 6); // As without a row.
    CHECK(panel.covers(areas.panelRow));
    const auto beside = areas.panelTitle.withLeft(areas.panelRow.getRight());
    CHECK_FALSE(panel.covers(beside));
    const auto middle = beside.getCentre() - panel.getPosition();
    CHECK_FALSE(panel.hitTest(middle.x, middle.y));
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
