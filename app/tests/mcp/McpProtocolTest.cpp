// Unit tests for MCP JSON-RPC 2.0 dispatch, HTTP localhost boundary guards, and modular tool registration.

#include "app.h"
#include "mcp/McpDomains.h"
#include "mcp/McpHttp.h"
#include "mcp/McpJsonRpc.h"
#include "mcp/McpRegistry.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace iconsequence::mcp;

namespace {

juce::var parseJson(const juce::String& text)
{
    juce::var result;
    REQUIRE(juce::JSON::parse(text, result).wasOk());
    return result;
}

juce::String toJson(const juce::var& value)
{
    return juce::JSON::toString(value, true);
}

void registerDemoDomain(ToolRegistry& registry)
{
    auto props = makeObject();
    props->setProperty("value", makeIntegerProperty("Demo integer", 1, 10));
    registry.registerTool({
        .name = "demo_echo",
        .domain = "demo",
        .description = "Echoes an integer for domain registration tests.",
        .inputSchema = makeObjectSchema(props, {"value"}),
        .handler = [](ToolContext&, const juce::var& arguments) -> ToolCallResult {
            auto* obj = arguments.getDynamicObject();
            if (obj == nullptr)
                return invalidParams("arguments must be an object");
            juce::String error;
            const auto value = getStrictInt(obj->getProperties(), "value", true, error);
            if (!value)
                return invalidParams(error);
            auto payload = makeObject();
            payload->setProperty("echoed", *value);
            return toolOk(payload);
        },
    });
}

} // namespace

TEST_CASE("MCP modular registry supports registering independent domains and listing all Phase 1 tools")
{
    ToolRegistry registry;
    registerAllDomains(registry);

    const std::vector<juce::String> expectedPhase1Tools{
        "get_song_state", "list_tracks", "list_patterns", "list_instruments", "list_effects", "get_transport",
        "play",           "stop",        "set_tempo",     "set_shuffle",      "set_loop",     "set_half_speed",
        "set_metronome",  "new_song",    "open_song",     "save_song",        "undo",         "redo",
    };

    for (const auto& name : expectedPhase1Tools) {
        CAPTURE(name);
        CHECK(registry.hasTool(name));
        const auto* def = registry.findTool(name);
        REQUIRE(def != nullptr);
        CHECK(def->description.isNotEmpty());
        CHECK(def->inputSchema.isObject());
    }

    // Future phases (2-5) can register additional domains cleanly without touching existing domains.
    registry.registerDomain(&registerDemoDomain);
    CHECK(registry.hasTool("demo_echo"));
    CHECK(registry.findTool("demo_echo")->domain == "demo");
}

TEST_CASE("MCP JSON-RPC 2.0 handles initialize, notifications/initialized, ping, and tools/list")
{
    ToolRegistry registry;
    registerAllDomains(registry);
    JsonRpcDispatcher dispatcher{registry, "0.1.0-test"};
    const auto noopInvoke = [](const juce::String&, const juce::var&) -> ToolCallResult {
        return invalidParams("unexpected tool invocation");
    };

    SUBCASE("initialize negotiates protocol version and advertises tools capability")
    {
        const auto out = dispatcher.handleMessage(
            R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-03-26","capabilities":{},"clientInfo":{"name":"test-client","version":"1.0"}}})",
            noopInvoke);
        CHECK(out.httpStatus == 200);
        CHECK(out.hasBody);
        CHECK(out.startedSession);
        CHECK(out.body["jsonrpc"] == "2.0");
        CHECK(static_cast<int>(out.body["id"]) == 1);
        CHECK(out.body["result"]["protocolVersion"] == "2025-03-26");
        CHECK(out.body["result"]["serverInfo"]["name"] == "RibBit");
        CHECK(out.body["result"]["serverInfo"]["version"] == "0.1.0-test");
        CHECK(out.body["result"]["capabilities"]["tools"].isObject());
    }

    SUBCASE("notifications/initialized returns 202 Accepted with no body")
    {
        const auto out =
            dispatcher.handleMessage(R"({"jsonrpc":"2.0","method":"notifications/initialized"})", noopInvoke);
        CHECK(out.httpStatus == 202);
        CHECK_FALSE(out.hasBody);
    }

    SUBCASE("ping returns empty object result")
    {
        const auto out = dispatcher.handleMessage(R"({"jsonrpc":"2.0","id":"p1","method":"ping"})", noopInvoke);
        CHECK(out.httpStatus == 200);
        CHECK(out.hasBody);
        CHECK(out.body["id"] == "p1");
        CHECK(out.body["result"].isObject());
    }

    SUBCASE("tools/list returns every registered tool with schema")
    {
        const auto out = dispatcher.handleMessage(R"({"jsonrpc":"2.0","id":2,"method":"tools/list"})", noopInvoke);
        CHECK(out.httpStatus == 200);
        REQUIRE(out.body["result"]["tools"].isArray());
        CHECK(out.body["result"]["tools"].size() >= 18);
    }
}

TEST_CASE("MCP JSON-RPC 2.0 returns standard error codes for malformed JSON, unknown methods, and unknown tools")
{
    ToolRegistry registry;
    registerAllDomains(registry);
    JsonRpcDispatcher dispatcher{registry, "0.1.0"};
    const auto realInvoke = [&](const juce::String& name, const juce::var&) -> ToolCallResult {
        if (!registry.hasTool(name))
            return invalidParams("Unknown tool: " + name);
        return toolOk(makeObject());
    };

    SUBCASE("parse error returns -32700")
    {
        const auto out = dispatcher.handleMessage("{not valid json", realInvoke);
        CHECK(out.httpStatus == 400);
        CHECK(out.hasBody);
        CHECK(static_cast<int>(out.body["error"]["code"]) == parseErrorCode);
    }

    SUBCASE("wrong jsonrpc version returns -32600")
    {
        const auto out = dispatcher.handleMessage(R"({"jsonrpc":"1.0","id":5,"method":"ping"})", realInvoke);
        CHECK(out.httpStatus == 200);
        CHECK(static_cast<int>(out.body["error"]["code"]) == invalidRequestCode);
    }

    SUBCASE("unknown method returns -32601")
    {
        const auto out =
            dispatcher.handleMessage(R"({"jsonrpc":"2.0","id":6,"method":"resources/explode"})", realInvoke);
        CHECK(out.httpStatus == 200);
        CHECK(static_cast<int>(out.body["error"]["code"]) == methodNotFoundCode);
    }

    SUBCASE("unknown tool returns -32602")
    {
        const auto out = dispatcher.handleMessage(
            R"({"jsonrpc":"2.0","id":7,"method":"tools/call","params":{"name":"no_such_tool","arguments":{}}})",
            realInvoke);
        CHECK(out.httpStatus == 200);
        CHECK(static_cast<int>(out.body["error"]["code"]) == invalidParamsCode);
    }

    SUBCASE("non-object arguments returns -32602")
    {
        const auto out = dispatcher.handleMessage(
            R"({"jsonrpc":"2.0","id":8,"method":"tools/call","params":{"name":"get_transport","arguments":"bad"}})",
            realInvoke);
        CHECK(out.httpStatus == 200);
        CHECK(static_cast<int>(out.body["error"]["code"]) == invalidParamsCode);
    }
}

TEST_CASE("MCP HTTP layer parses Streamable HTTP requests and enforces localhost Host and Origin guards")
{
    CHECK(isAllowedLocalhostHost("127.0.0.1"));
    CHECK(isAllowedLocalhostHost("127.0.0.1:47192"));
    CHECK(isAllowedLocalhostHost("localhost"));
    CHECK(isAllowedLocalhostHost("localhost:47192"));
    CHECK_FALSE(isAllowedLocalhostHost("0.0.0.0:47192"));
    CHECK_FALSE(isAllowedLocalhostHost("192.168.1.20:47192"));
    CHECK_FALSE(isAllowedLocalhostHost("evil.example.com"));

    CHECK(isAllowedLocalhostOrigin(""));
    CHECK(isAllowedLocalhostOrigin("http://127.0.0.1"));
    CHECK(isAllowedLocalhostOrigin("http://127.0.0.1:47192"));
    CHECK(isAllowedLocalhostOrigin("http://localhost:3000"));
    CHECK_FALSE(isAllowedLocalhostOrigin("https://evil.example.com"));
    CHECK_FALSE(isAllowedLocalhostOrigin("http://127.0.0.1.evil.com"));

    const std::string body = R"({"jsonrpc":"2.0","id":1,"method":"ping"})";
    const std::string raw = "POST /mcp HTTP/1.1\r\n"
                            "Host: 127.0.0.1:47192\r\n"
                            "Content-Type: application/json\r\n"
                            "Content-Length: " +
                            std::to_string(body.size()) + "\r\n\r\n" + body;
    const auto parsed = parseHttpRequest(raw);
    REQUIRE(parsed.status == HttpParseStatus::complete);
    CHECK(parsed.request.method == "POST");
    CHECK(parsed.request.target == "/mcp");
    CHECK(parsed.request.headers.at("host") == "127.0.0.1:47192");
    CHECK(parsed.request.body == juce::String(body));
    CHECK(toJson(parseJson(parsed.request.body)).contains("\"ping\""));
}
