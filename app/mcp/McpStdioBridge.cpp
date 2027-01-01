#include "McpStdioBridge.h"
#include "McpTypes.h"

#include <juce_core/juce_core.h>

#include <string>

namespace iconsequence::mcp {

namespace stdio_detail {

struct BridgeReply {
    bool connected = false;
    int statusCode = 0;
    juce::String sessionId;
    juce::String body;
};

BridgeReply postJsonRpc(int port, const std::string& jsonLine, const juce::String& sessionId)
{
    BridgeReply reply;
    juce::StreamingSocket socket;
    if (!socket.connect(localhostAddress, port, 3000))
        return reply;
    reply.connected = true;

    std::string request = "POST " + std::string(endpointPath) +
                          " HTTP/1.1\r\n"
                          "Host: " +
                          std::string(localhostAddress) + ":" + std::to_string(port) +
                          "\r\n"
                          "Content-Type: application/json\r\n"
                          "Accept: application/json\r\n";
    if (sessionId.isNotEmpty())
        request += "Mcp-Session-Id: " + sessionId.toStdString() + "\r\n";
    request += "Content-Length: " + std::to_string(jsonLine.size()) +
               "\r\n"
               "Connection: close\r\n\r\n" +
               jsonLine;

    std::size_t sent = 0;
    while (sent < request.size()) {
        if (socket.waitUntilReady(false, 3000) != 1)
            return reply;
        const int n = socket.write(request.data() + sent, static_cast<int>(request.size() - sent));
        if (n <= 0)
            return reply;
        sent += static_cast<std::size_t>(n);
    }

    std::string raw;
    char chunk[4096];
    for (;;) {
        const int ready = socket.waitUntilReady(true, 10000);
        if (ready <= 0)
            break;
        const int n = socket.read(chunk, static_cast<int>(sizeof(chunk)), false);
        if (n <= 0)
            break;
        raw.append(chunk, static_cast<std::size_t>(n));
    }

    const auto headerEnd = raw.find("\r\n\r\n");
    if (headerEnd == std::string::npos)
        return reply;

    const auto lines = juce::StringArray::fromLines(juce::String::fromUTF8(raw.data(), static_cast<int>(headerEnd)));
    if (!lines.isEmpty()) {
        const auto parts = juce::StringArray::fromTokens(lines[0], " ", "");
        if (parts.size() >= 2)
            reply.statusCode = parts[1].getIntValue();
    }
    for (int i = 1; i < lines.size(); ++i) {
        const int colon = lines[i].indexOfChar(':');
        if (colon > 0 && lines[i].substring(0, colon).trim().equalsIgnoreCase("mcp-session-id"))
            reply.sessionId = lines[i].substring(colon + 1).trim();
    }
    reply.body = juce::String::fromUTF8(raw.data() + headerEnd + 4, static_cast<int>(raw.size() - (headerEnd + 4)));
    return reply;
}

juce::String makeUnavailableError(const std::string& jsonLine, int port)
{
    juce::var parsed;
    if (juce::JSON::parse(juce::String::fromUTF8(jsonLine.data(), static_cast<int>(jsonLine.size())), parsed).failed())
        return {};
    const auto* obj = parsed.getDynamicObject();
    if (obj == nullptr || !obj->getProperties().contains("id"))
        return {};

    auto err = makeObject();
    err->setProperty("code", -32000);
    err->setProperty("message", "Could not connect to RibBit MCP server at http://127.0.0.1:" + juce::String(port) +
                                    "/mcp. Start RibBit and enable MCP in Settings.");
    auto envelope = makeObject();
    envelope->setProperty("jsonrpc", "2.0");
    envelope->setProperty("id", obj->getProperties()["id"]);
    envelope->setProperty("error", toVar(err));
    return juce::JSON::toString(toVar(envelope), true);
}

} // namespace stdio_detail

int runStdioBridge(int port, std::istream& input, std::ostream& output)
{
    juce::String sessionId;
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const auto trimmed = juce::String::fromUTF8(line.data(), static_cast<int>(line.size())).trim();
        if (trimmed.isEmpty())
            continue;

        const auto reply = stdio_detail::postJsonRpc(port, trimmed.toStdString(), sessionId);
        if (reply.sessionId.isNotEmpty())
            sessionId = reply.sessionId;

        if (!reply.connected) {
            const auto err = stdio_detail::makeUnavailableError(trimmed.toStdString(), port);
            if (err.isNotEmpty()) {
                output << err.toStdString() << '\n';
                output.flush();
            }
            continue;
        }

        if (reply.statusCode == 202 || reply.body.trim().isEmpty())
            continue;

        output << reply.body.replace("\r", "").replace("\n", " ").trim().toStdString() << '\n';
        output.flush();
    }
    return 0;
}

} // namespace iconsequence::mcp
