#include "McpJsonRpc.h"

namespace iconsequence::mcp {

namespace rpc_detail {

juce::var makeResultEnvelope(const juce::var& id, const juce::var& result)
{
    auto envelope = makeObject();
    envelope->setProperty("jsonrpc", "2.0");
    envelope->setProperty("id", id);
    envelope->setProperty("result", result);
    return toVar(envelope);
}

juce::var makeErrorEnvelope(const juce::var& id, int code, const juce::String& message, const juce::var& data = {})
{
    auto err = makeObject();
    err->setProperty("code", code);
    err->setProperty("message", message);
    if (!data.isVoid())
        err->setProperty("data", data);

    auto envelope = makeObject();
    envelope->setProperty("jsonrpc", "2.0");
    envelope->setProperty("id", id);
    envelope->setProperty("error", toVar(err));
    return toVar(envelope);
}

juce::String negotiateProtocolVersion(const juce::var& params)
{
    if (const auto* obj = params.getDynamicObject()) {
        const auto requested = obj->getProperty("protocolVersion");
        if (requested.isString()) {
            const auto value = requested.toString();
            if (value == "2025-06-18" || value == "2025-03-26" || value == "2024-11-05")
                return value;
        }
    }
    return defaultProtocolVersion;
}

juce::var formatToolOutput(const ToolOutput& output)
{
    auto contentItem = makeObject();
    contentItem->setProperty("type", "text");
    const auto text =
        output.text.isNotEmpty()
            ? output.text
            : (output.structured.isVoid() ? juce::String("{}") : juce::JSON::toString(output.structured, true));
    contentItem->setProperty("text", text);

    juce::Array<juce::var> contentArray;
    contentArray.add(toVar(contentItem));

    auto result = makeObject();
    result->setProperty("content", contentArray);
    if (!output.structured.isVoid())
        result->setProperty("structuredContent", output.structured);
    result->setProperty("isError", output.isError);
    return toVar(result);
}

} // namespace rpc_detail

JsonRpcDispatcher::JsonRpcDispatcher(const ToolRegistry& registryToUse, juce::String serverVersion)
    : registry(registryToUse), version(std::move(serverVersion))
{
}

DispatchOutcome JsonRpcDispatcher::handleMessage(const juce::String& rawJson, const ToolInvoker& invokeTool) const
{
    juce::var parsed;
    const auto status = juce::JSON::parse(rawJson, parsed);
    if (status.failed()) {
        return {.httpStatus = 400,
                .hasBody = true,
                .body = rpc_detail::makeErrorEnvelope(juce::var(), parseErrorCode,
                                                      "Parse error: " + status.getErrorMessage())};
    }

    const auto* obj = parsed.getDynamicObject();
    if (obj == nullptr) {
        return {.httpStatus = 200,
                .hasBody = true,
                .body = rpc_detail::makeErrorEnvelope(juce::var(), invalidRequestCode,
                                                      "JSON-RPC request must be a JSON object.")};
    }

    return handleObject(*obj, invokeTool);
}

DispatchOutcome JsonRpcDispatcher::handleObject(const juce::DynamicObject& request, const ToolInvoker& invokeTool) const
{
    const auto& props = request.getProperties();
    const bool hasId = props.contains("id");
    const juce::var id = hasId ? props["id"] : juce::var();

    const auto jsonrpc = props["jsonrpc"];
    if (!jsonrpc.isString() || jsonrpc.toString() != "2.0") {
        return {.httpStatus = 200,
                .hasBody = true,
                .body = rpc_detail::makeErrorEnvelope(id, invalidRequestCode, "Field 'jsonrpc' must be '2.0'.")};
    }

    const auto methodVar = props["method"];
    if (!methodVar.isString() || methodVar.toString().isEmpty()) {
        return {.httpStatus = 200,
                .hasBody = true,
                .body = rpc_detail::makeErrorEnvelope(id, invalidRequestCode,
                                                      "Field 'method' must be a non-empty string.")};
    }

    const auto method = methodVar.toString();
    const juce::var params = props["params"];

    if (!hasId) {
        // JSON-RPC 2.0 notification (e.g. notifications/initialized, notifications/cancelled).
        return {.httpStatus = 202, .hasBody = false};
    }

    if (method == "initialize") {
        auto toolsCap = makeObject();
        toolsCap->setProperty("listChanged", false);
        auto capabilities = makeObject();
        capabilities->setProperty("tools", toVar(toolsCap));

        auto serverInfo = makeObject();
        serverInfo->setProperty("name", "RibBit");
        serverInfo->setProperty("version", version);

        auto result = makeObject();
        result->setProperty("protocolVersion", rpc_detail::negotiateProtocolVersion(params));
        result->setProperty("capabilities", toVar(capabilities));
        result->setProperty("serverInfo", toVar(serverInfo));

        return {.httpStatus = 200,
                .hasBody = true,
                .body = rpc_detail::makeResultEnvelope(id, toVar(result)),
                .startedSession = true};
    }

    if (method == "ping") {
        return {.httpStatus = 200, .hasBody = true, .body = rpc_detail::makeResultEnvelope(id, toVar(makeObject()))};
    }

    if (method == "tools/list") {
        return {.httpStatus = 200,
                .hasBody = true,
                .body = rpc_detail::makeResultEnvelope(id, registry.listToolsPayload())};
    }

    if (method == "tools/call") {
        const auto* paramsObj = params.getDynamicObject();
        if (paramsObj == nullptr) {
            return {.httpStatus = 200,
                    .hasBody = true,
                    .body =
                        rpc_detail::makeErrorEnvelope(id, invalidParamsCode, "tools/call params must be an object.")};
        }
        const auto& paramProps = paramsObj->getProperties();
        const auto nameVar = paramProps["name"];
        if (!nameVar.isString() || nameVar.toString().isEmpty()) {
            return {.httpStatus = 200,
                    .hasBody = true,
                    .body = rpc_detail::makeErrorEnvelope(id, invalidParamsCode,
                                                          "tools/call requires a non-empty string 'name'.")};
        }
        const auto toolName = nameVar.toString();

        juce::var arguments = toVar(makeObject());
        if (paramProps.contains("arguments") && !paramProps["arguments"].isVoid()) {
            if (!paramProps["arguments"].isObject()) {
                return {.httpStatus = 200,
                        .hasBody = true,
                        .body = rpc_detail::makeErrorEnvelope(id, invalidParamsCode,
                                                              "tools/call 'arguments' must be a JSON object.")};
            }
            arguments = paramProps["arguments"];
        }

        if (!registry.hasTool(toolName)) {
            return {.httpStatus = 200,
                    .hasBody = true,
                    .body = rpc_detail::makeErrorEnvelope(id, invalidParamsCode, "Unknown tool: " + toolName)};
        }

        const auto callResult = invokeTool(toolName, arguments);
        if (const auto* err = std::get_if<JsonRpcError>(&callResult)) {
            return {.httpStatus = 200,
                    .hasBody = true,
                    .body = rpc_detail::makeErrorEnvelope(id, err->code, err->message, err->data)};
        }

        const auto& output = std::get<ToolOutput>(callResult);
        return {.httpStatus = 200,
                .hasBody = true,
                .body = rpc_detail::makeResultEnvelope(id, rpc_detail::formatToolOutput(output))};
    }

    return {.httpStatus = 200,
            .hasBody = true,
            .body = rpc_detail::makeErrorEnvelope(id, methodNotFoundCode, "Method not found: " + method)};
}

} // namespace iconsequence::mcp
