#include "McpDomains.h"

#include "domains/GridTools.h"
#include "domains/InspectionTools.h"
#include "domains/InstrumentsTools.h"
#include "domains/SongTools.h"
#include "domains/TransportTools.h"

namespace iconsequence::mcp {

void registerAllDomains(ToolRegistry& registry)
{
    registry.registerDomain(&registerInspectionTools);
    registry.registerDomain(&registerTransportTools);
    registry.registerDomain(&registerSongTools);
    registry.registerDomain(&registerGridTools);
    registry.registerDomain(&registerInstrumentsTools);
}

} // namespace iconsequence::mcp
