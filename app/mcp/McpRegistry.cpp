#include "McpRegistry.h"

namespace iconsequence::mcp {

void ToolRegistry::registerTool(ToolDefinition definition)
{
    jassert(definition.name.isNotEmpty());
    jassert(definition.handler != nullptr);
    if (const auto existing = indexByName.find(definition.name); existing != indexByName.end()) {
        definitions[existing->second] = std::move(definition);
        return;
    }
    indexByName.emplace(definition.name, definitions.size());
    definitions.push_back(std::move(definition));
}

void ToolRegistry::registerDomain(DomainRegistrar registrar)
{
    if (registrar != nullptr)
        registrar(*this);
}

void ToolRegistry::registerShutdownHook(std::function<void()> hook)
{
    if (hook != nullptr)
        shutdownHooks.push_back(std::move(hook));
}

void ToolRegistry::shutdown() const
{
    for (const auto& hook : shutdownHooks)
        hook();
}

bool ToolRegistry::hasTool(const juce::String& name) const
{
    return indexByName.contains(name);
}

const ToolDefinition* ToolRegistry::findTool(const juce::String& name) const
{
    const auto found = indexByName.find(name);
    return found == indexByName.end() ? nullptr : &definitions[found->second];
}

juce::var ToolRegistry::listToolsPayload() const
{
    juce::Array<juce::var> list;
    for (const auto& def : definitions) {
        auto item = makeObject();
        item->setProperty("name", def.name);
        item->setProperty("description", def.description);
        item->setProperty("inputSchema", def.inputSchema.isObject() ? def.inputSchema : makeObjectSchema());
        list.add(toVar(item));
    }
    auto result = makeObject();
    result->setProperty("tools", list);
    return toVar(result);
}

ToolCallResult ToolRegistry::callTool(const juce::String& name, ToolContext& context, const juce::var& arguments) const
{
    const auto* def = findTool(name);
    if (def == nullptr)
        return invalidParams("Unknown tool: " + name);
    const juce::var safeArgs = arguments.isObject() ? arguments : toVar(makeObject());
    return def->handler(context, safeArgs);
}

} // namespace iconsequence::mcp
