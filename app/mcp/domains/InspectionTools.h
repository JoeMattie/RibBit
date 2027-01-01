#pragma once

#include "../McpRegistry.h"

namespace iconsequence::mcp {

juce::DynamicObject::Ptr buildTransportPayload(const ToolContext& context);
void registerInspectionTools(ToolRegistry&);

} // namespace iconsequence::mcp
