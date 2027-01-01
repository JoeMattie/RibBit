// Settings UI tests for the MCP section: toggle, port config, live endpoint/status, conflict warning, and config copy.

#include "../HiddenWindow.h"
#include "../Messages.h"
#include "../controls/Rig.h"
#include "app.h"
#include "mcp/McpSettings.h"
#include "options/SettingsPage.h"
#include "shell/LargePanel.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {

template <typename Kind>
Kind* partOf(juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (auto* match = dynamic_cast<Kind*>(child))
            return match;
        if (auto* inside = partOf<Kind>(*child))
            return inside;
    }
    return nullptr;
}

juce::Button& buttonWithText(juce::Component& parent, const juce::String& text)
{
    const std::function<juce::Button*(juce::Component&)> search = [&](juce::Component& comp) -> juce::Button* {
        for (auto* child : comp.getChildren()) {
            if (auto* btn = dynamic_cast<juce::Button*>(child);
                btn != nullptr && (btn->getButtonText() == text || btn->getTitle() == text))
                return btn;
            if (auto* inside = search(*child))
                return inside;
        }
        return nullptr;
    };
    auto* found = search(parent);
    REQUIRE_MESSAGE(found != nullptr, "No button named ", text);
    return *found;
}

int pickFreeLocalPort()
{
    juce::StreamingSocket probe;
    REQUIRE(probe.createListener(0, "127.0.0.1"));
    const int port = probe.getBoundPort();
    probe.close();
    REQUIRE(port >= mcp::lowestUserPort);
    return port;
}

struct McpSettingsRig {
    explicit McpSettingsRig(const juce::PropertySet& settings = {})
        : model(std::make_unique<juce::PropertySet>(settings)), page(model), window(page)
    {
        window.setWantsKeyboardFocus(true);
        for (const auto* text : {"Options", "Settings"}) {
            buttonWithText(page, text).onClick();
            test::deliverMessages();
        }
        auto* largePanel = partOf<LargePanel>(page);
        REQUIRE(largePanel != nullptr);
        REQUIRE(largePanel->getTitle() == "Settings");

        buttonWithText(page, "MCP").onClick();
        test::deliverMessages();
        REQUIRE(partOf<McpSettings>(page) != nullptr);
    }

    McpSettings& mcpSection()
    {
        auto* section = partOf<McpSettings>(page);
        REQUIRE(section != nullptr);
        return *section;
    }

    juce::ToggleButton& enableToggle()
    {
        return test::find<juce::ToggleButton>(mcpSection(), "Enable local MCP server");
    }
    juce::TextEditor& portEditor() { return test::find<juce::TextEditor>(mcpSection(), "MCP port"); }
    juce::TextButton& applyPortButton() { return test::find<juce::TextButton>(mcpSection(), "Apply MCP port"); }
    juce::Label& statusLabel() { return test::find<juce::Label>(mcpSection(), "MCP status"); }
    juce::TextEditor& snippetEditor() { return test::find<juce::TextEditor>(mcpSection(), "MCP client config"); }
    juce::TextButton& copyConfigButton() { return test::find<juce::TextButton>(mcpSection(), "Copy MCP config"); }

    AppModel model;
    PageView page;
    test::HiddenWindow window;
    AppContext& app = page.appContext();
};

} // namespace

TEST_CASE("Settings MCP section toggles the local server, persists settings, and shows endpoint and config snippet")
{
    const int port = pickFreeLocalPort();
    juce::PropertySet initialSettings;
    initialSettings.setValue("mcp.port", port);

    McpSettingsRig rig{initialSettings};

    CHECK_FALSE(rig.enableToggle().getToggleState());
    CHECK_FALSE(rig.app.mcp.status().isRunning());
    CHECK(rig.statusLabel().getText().containsIgnoreCase("Stopped"));
    CHECK(rig.snippetEditor().getText().contains("http://127.0.0.1:" + juce::String(port) + "/mcp"));

    // Enable MCP server via the Settings UI toggle.
    rig.enableToggle().setToggleState(true, juce::sendNotificationSync);
    test::deliverMessages();
    CHECK(rig.enableToggle().getToggleState());
    CHECK(rig.app.mcp.status().isRunning());
    CHECK(rig.app.settings.getBoolValue("mcp.enabled", false));
    CHECK(rig.statusLabel().getText().contains("http://127.0.0.1:" + juce::String(port) + "/mcp"));

    // Copy config snippet button puts valid JSON with endpoint into system clipboard.
    rig.copyConfigButton().onClick();
    test::deliverMessages();
    const auto copied = juce::SystemClipboard::getTextFromClipboard();
    juce::var parsed;
    CHECK(juce::JSON::parse(copied, parsed).wasOk());
    CHECK(copied.contains("http://127.0.0.1:" + juce::String(port) + "/mcp"));

    // Change port while running and apply.
    const int nextPort = pickFreeLocalPort();
    rig.portEditor().setText(juce::String(nextPort), true);
    test::deliverMessages();
    rig.applyPortButton().onClick();
    test::deliverMessages();
    CHECK(rig.app.mcp.status().isRunning());
    CHECK(rig.app.mcp.boundPort() == nextPort);
    CHECK(rig.app.settings.getIntValue("mcp.port", 0) == nextPort);
    CHECK(rig.statusLabel().getText().contains("http://127.0.0.1:" + juce::String(nextPort) + "/mcp"));
    CHECK(rig.snippetEditor().getText().contains("http://127.0.0.1:" + juce::String(nextPort) + "/mcp"));

    // Disable MCP server via toggle.
    rig.enableToggle().setToggleState(false, juce::sendNotificationSync);
    test::deliverMessages();
    CHECK_FALSE(rig.enableToggle().getToggleState());
    CHECK_FALSE(rig.app.mcp.status().isRunning());
    CHECK_FALSE(rig.app.settings.getBoolValue("mcp.enabled", true));
    CHECK(rig.statusLabel().getText().containsIgnoreCase("Stopped"));
}

TEST_CASE("Settings MCP section surfaces port conflict clearly when port is already taken")
{
    juce::StreamingSocket blocker;
    REQUIRE(blocker.createListener(0, "127.0.0.1"));
    const int takenPort = blocker.getBoundPort();

    juce::PropertySet initialSettings;
    initialSettings.setValue("mcp.port", takenPort);

    McpSettingsRig rig{initialSettings};
    rig.enableToggle().setToggleState(true, juce::sendNotificationSync);
    test::deliverMessages();

    CHECK_FALSE(rig.app.mcp.status().isRunning());
    CHECK(rig.app.mcp.status().kind == McpStatusKind::portConflict);
    CHECK(rig.statusLabel().getText().contains(juce::String(takenPort)));

    blocker.close();
}
