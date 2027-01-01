#pragma once

#include "McpTypes.h"

#include <cstddef>
#include <map>
#include <vector>

namespace iconsequence::mcp {

class ToolRegistry;
using DomainRegistrar = void (*)(ToolRegistry&);

// Central registry of MCP tools grouped by domain.
// Future phases (Patterns/Notes, Instruments/Presets, Mixer/FX/Pedals, Automation/Export/Templates)
// each supply their own DomainRegistrar without modifying existing domain modules.
class ToolRegistry final {
public:
    void registerTool(ToolDefinition);
    void registerDomain(DomainRegistrar);
    void registerShutdownHook(std::function<void()>);
    void shutdown() const;

    bool hasTool(const juce::String& name) const;
    const ToolDefinition* findTool(const juce::String& name) const;
    const std::vector<ToolDefinition>& tools() const { return definitions; }

    juce::var listToolsPayload() const;
    ToolCallResult callTool(const juce::String& name, ToolContext&, const juce::var& arguments) const;

private:
    std::vector<ToolDefinition> definitions;
    std::map<juce::String, std::size_t> indexByName;
    std::vector<std::function<void()>> shutdownHooks;
};

} // namespace iconsequence::mcp
