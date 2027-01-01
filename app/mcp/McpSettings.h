#pragma once

#include "McpServer.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace iconsequence {

// The MCP section in Settings: localhost-only server toggle, port setting, live status, and copyable client config.
class McpSettings final : public juce::Component, private juce::ChangeListener, private juce::TextEditor::Listener {
public:
    explicit McpSettings(McpServer&);
    ~McpSettings() override;

    void resized() override;
    void paint(juce::Graphics&) override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void textEditorTextChanged(juce::TextEditor&) override { refreshPortButton(); }
    void textEditorReturnKeyPressed(juce::TextEditor&) override { applyPort(); }

    void refresh();
    void refreshPortButton();
    void applyPort();
    std::optional<int> enteredPort() const;
    void showCopied(const juce::String& message);

    McpServer& server;
    juce::ToggleButton enableToggle{"Enable local MCP server"};
    juce::Label portLabel;
    juce::TextEditor portEditor;
    juce::TextButton applyPortButton{"Apply"};
    juce::Label statusLabel;
    juce::Label snippetLabel;
    juce::Label copiedLabel;
    juce::TextEditor snippetEditor;
    juce::TextButton copyConfigButton{"Copy config"};
    juce::TextButton copyUrlButton{"Copy URL"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(McpSettings)
};

} // namespace iconsequence
