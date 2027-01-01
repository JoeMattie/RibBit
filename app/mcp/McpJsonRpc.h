#pragma once

#include "McpRegistry.h"

#include <functional>

namespace iconsequence::mcp {

struct DispatchOutcome {
    int httpStatus = 200;
    bool hasBody = true;
    juce::var body;
    bool startedSession = false;
};

// Pure JSON-RPC 2.0 + MCP protocol dispatcher.
// Delegates `tools/call` through `invokeTool` so the server can marshal tool calls onto the JUCE message thread.
class JsonRpcDispatcher final {
public:
    using ToolInvoker = std::function<ToolCallResult(const juce::String& name, const juce::var& arguments)>;

    JsonRpcDispatcher(const ToolRegistry& registry, juce::String serverVersion);

    DispatchOutcome handleMessage(const juce::String& rawJson, const ToolInvoker& invokeTool) const;

private:
    DispatchOutcome handleObject(const juce::DynamicObject& request, const ToolInvoker& invokeTool) const;

    const ToolRegistry& registry;
    juce::String version;
};

} // namespace iconsequence::mcp
