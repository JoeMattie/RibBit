#pragma once

#include "McpRegistry.h"

namespace iconsequence::mcp {

// Registers all compiled-in MCP tool domains.
// Phases 2-5 each add their own domain module under app/mcp/domains/ and one line in McpDomains.cpp.
void registerAllDomains(ToolRegistry&);

} // namespace iconsequence::mcp
