#include "McpDomains.h"

#include "domains/AutomationExportViewTools.h"
#include "domains/GridTools.h"
#include "domains/InspectionTools.h"
#include "domains/InstrumentsTools.h"
#include "domains/MixerFxTools.h"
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
    registry.registerDomain(&registerMixerFxTools);
    registry.registerDomain(&registerAutomationExportViewTools);
}

} // namespace iconsequence::mcp
