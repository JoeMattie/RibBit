#pragma once

#include <istream>
#include <ostream>

namespace iconsequence::mcp {

// Lightweight stdio bridge for stdio-only MCP clients (e.g. Claude Desktop).
// Reads newline-delimited JSON-RPC 2.0 lines from `input`, forwards them to the local RibBit Streamable HTTP MCP
// endpoint on 127.0.0.1:<port>/mcp, and writes responses to `output`. Returns 0 on clean EOF.
int runStdioBridge(int port, std::istream& input, std::ostream& output);

} // namespace iconsequence::mcp
