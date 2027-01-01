#include "McpSettings.h"

#include "../look/Look.h"

namespace iconsequence {

namespace mcp_settings_detail {
constexpr int topMargin = 4;
constexpr int labelHeight = 20;
constexpr int toggleWidth = 240;
constexpr int portWidth = 96;
constexpr int applyWidth = 84;
constexpr int copyConfigWidth = 132;
constexpr int copyUrlWidth = 112;
constexpr int snippetHeight = 64;
} // namespace mcp_settings_detail

McpSettings::McpSettings(McpServer& mcpServer) : server(mcpServer)
{
    enableToggle.setTitle("Enable local MCP server");
    enableToggle.setTooltip("Listen on 127.0.0.1 only so local MCP clients can inspect and control RibBit");
    enableToggle.onClick = [this] {
        server.setEnabled(enableToggle.getToggleState());
        refresh();
    };

    const auto styleQuietLabel = [this](juce::Label& label, const juce::String& text) {
        label.setText(text, juce::dontSendNotification);
        label.setFont(look::font::label());
        look::setColour(label, juce::Label::textColourId, &look::Skin::textQuiet);
        addAndMakeVisible(label);
    };

    styleQuietLabel(portLabel, "Port (1024-65535)");
    styleQuietLabel(snippetLabel, "Client config (Streamable HTTP, localhost 127.0.0.1 only)");
    styleQuietLabel(copiedLabel, {});
    copiedLabel.setJustificationType(juce::Justification::centredRight);

    portEditor.setTitle("MCP port");
    portEditor.setTooltip("Local TCP port on 127.0.0.1");
    portEditor.setInputRestrictions(5, "0123456789");
    portEditor.setFont(look::font::readout());
    portEditor.setJustification(juce::Justification::centredLeft);
    portEditor.setText(juce::String(server.configuredPort()), juce::dontSendNotification);
    portEditor.addListener(this);

    applyPortButton.setTitle("Apply MCP port");
    applyPortButton.setTooltip("Save port and restart the local MCP server if running");
    applyPortButton.onClick = [this] { applyPort(); };

    statusLabel.setTitle("MCP status");
    statusLabel.setFont(look::font::body());
    statusLabel.setJustificationType(juce::Justification::centredLeft);

    snippetEditor.setTitle("MCP client config");
    snippetEditor.setTooltip("Copy into your MCP client configuration (localhost 127.0.0.1 only)");
    snippetEditor.setMultiLine(true, false);
    snippetEditor.setReadOnly(true);
    snippetEditor.setScrollbarsShown(false);
    snippetEditor.setFont(look::font::fixedWidth());
    look::setColour(snippetEditor, juce::TextEditor::backgroundColourId, &look::Skin::page);
    look::setColour(snippetEditor, juce::TextEditor::outlineColourId, &look::Skin::outline);
    look::setColour(snippetEditor, juce::TextEditor::textColourId, &look::Skin::text);

    copyConfigButton.setTitle("Copy MCP config");
    copyConfigButton.setTooltip("Copy the JSON client configuration snippet to the clipboard");
    copyConfigButton.onClick = [this] {
        juce::SystemClipboard::copyTextToClipboard(server.clientConfigSnippet());
        showCopied("Config copied");
    };

    copyUrlButton.setTitle("Copy MCP URL");
    copyUrlButton.setTooltip("Copy the local MCP endpoint URL to the clipboard");
    copyUrlButton.onClick = [this] {
        juce::SystemClipboard::copyTextToClipboard(server.status().endpointUrl());
        showCopied("URL copied");
    };

    for (auto* control :
         std::initializer_list<juce::Component*>{&enableToggle, &portEditor, &applyPortButton, &statusLabel,
                                                 &snippetEditor, &copyConfigButton, &copyUrlButton})
        addAndMakeVisible(control);

    server.changes.addChangeListener(this);
    refresh();
}

McpSettings::~McpSettings()
{
    server.changes.removeChangeListener(this);
    portEditor.removeListener(this);
}

void McpSettings::paint(juce::Graphics&) {}

void McpSettings::resized()
{
    using namespace mcp_settings_detail;
    constexpr int gap = look::size::gap;
    auto area = getLocalBounds().reduced(gap, 0).withTrimmedTop(topMargin);

    auto topLabels = area.removeFromTop(labelHeight);
    topLabels.removeFromLeft(toggleWidth + gap);
    portLabel.setBounds(topLabels.removeFromLeft(portWidth + gap + applyWidth));

    auto topControls = area.removeFromTop(look::size::touchTarget);
    enableToggle.setBounds(topControls.removeFromLeft(toggleWidth));
    topControls.removeFromLeft(gap);
    portEditor.setBounds(topControls.removeFromLeft(portWidth));
    topControls.removeFromLeft(gap);
    applyPortButton.setBounds(topControls.removeFromLeft(applyWidth));
    topControls.removeFromLeft(2 * gap);
    statusLabel.setBounds(topControls);

    area.removeFromTop(gap);
    auto snippetHeader = area.removeFromTop(labelHeight);
    copiedLabel.setBounds(snippetHeader.removeFromRight(copyConfigWidth + gap + copyUrlWidth));
    snippetLabel.setBounds(snippetHeader);

    auto bottomRow = area.removeFromTop(snippetHeight);
    auto buttonsArea = bottomRow.removeFromRight(copyConfigWidth + gap + copyUrlWidth);
    bottomRow.removeFromRight(gap);
    snippetEditor.setBounds(bottomRow);

    auto buttonRow = buttonsArea.withSizeKeepingCentre(buttonsArea.getWidth(), look::size::touchTarget);
    copyConfigButton.setBounds(buttonRow.removeFromLeft(copyConfigWidth));
    buttonRow.removeFromLeft(gap);
    copyUrlButton.setBounds(buttonRow.removeFromLeft(copyUrlWidth));
}

void McpSettings::refresh()
{
    const auto now = server.status();
    enableToggle.setToggleState(now.isRunning(), juce::dontSendNotification);

    const bool hasProblem = now.kind == McpStatusKind::portConflict || now.kind == McpStatusKind::error;
    look::setColour(statusLabel, juce::Label::textColourId,
                    hasProblem ? &look::Skin::warning : (now.isRunning() ? &look::Skin::text : &look::Skin::textQuiet));
    statusLabel.setText(now.message, juce::dontSendNotification);

    if (!portEditor.hasKeyboardFocus(true))
        portEditor.setText(juce::String(server.configuredPort()), juce::dontSendNotification);

    snippetEditor.setText(server.clientConfigSnippet(), juce::dontSendNotification);
    refreshPortButton();
}

void McpSettings::refreshPortButton()
{
    const auto candidate = enteredPort();
    applyPortButton.setEnabled(candidate.has_value() && *candidate != server.configuredPort());
}

void McpSettings::applyPort()
{
    if (const auto candidate = enteredPort()) {
        server.setPort(*candidate);
        refresh();
    }
}

std::optional<int> McpSettings::enteredPort() const
{
    const auto text = portEditor.getText().trim();
    if (text.isEmpty() || !text.containsOnly("0123456789"))
        return std::nullopt;
    const int port = text.getIntValue();
    if (port < mcp::lowestUserPort || port > mcp::highestPort)
        return std::nullopt;
    return port;
}

void McpSettings::showCopied(const juce::String& message)
{
    copiedLabel.setText(message, juce::dontSendNotification);
}

} // namespace iconsequence
