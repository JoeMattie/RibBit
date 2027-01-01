#include "McpDomains.h"

#include "domains/InspectionTools.h"
#include "domains/SongTools.h"
#include "domains/TransportTools.h"

namespace iconsequence::mcp {

void registerAllDomains(ToolRegistry& registry)
{
    registry.registerDomain(&registerInspectionTools);
    registry.registerDomain(&registerTransportTools);
    registry.registerDomain(&registerSongTools);
}

} // namespace iconsequence::mcp
