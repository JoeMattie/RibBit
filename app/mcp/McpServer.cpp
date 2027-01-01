#include "McpServer.h"
#include "McpDomains.h"
#include "McpHttp.h"

#include "../about/Build.h"

#if JUCE_WINDOWS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

#include <chrono>

namespace iconsequence {

namespace mcp_server_detail {

bool verifyLoopbackSocket(const juce::StreamingSocket& socket)
{
    const int handle = socket.getRawSocketHandle();
    if (handle < 0)
        return false;
    struct sockaddr_in addr{};
#if JUCE_WINDOWS
    int len = static_cast<int>(sizeof(addr));
    if (::getsockname(static_cast<SOCKET>(handle), reinterpret_cast<struct sockaddr*>(&addr), &len) != 0)
        return false;
#else
    socklen_t len = sizeof(addr);
    if (::getsockname(handle, reinterpret_cast<struct sockaddr*>(&addr), &len) != 0)
        return false;
#endif
    return addr.sin_family == AF_INET && ntohl(addr.sin_addr.s_addr) == INADDR_LOOPBACK;
}

bool writeAll(juce::StreamingSocket& socket, const std::string& data)
{
    std::size_t writtenTotal = 0;
    while (writtenTotal < data.size()) {
        if (socket.waitUntilReady(false, 2000) != 1)
            return false;
        const int written = socket.write(data.data() + writtenTotal, static_cast<int>(data.size() - writtenTotal));
        if (written <= 0)
            return false;
        writtenTotal += static_cast<std::size_t>(written);
    }
    return true;
}

juce::String stripQuery(const juce::String& target)
{
    const int q = target.indexOfChar('?');
    return q >= 0 ? target.substring(0, q) : target;
}

mcp::HttpResponse makePlainError(int code, const juce::String& reason, const juce::String& message)
{
    return {.statusCode = code,
            .reasonPhrase = reason,
            .headers = {{"Content-Type", "text/plain; charset=utf-8"}, {"Cache-Control", "no-store"}},
            .body = message};
}

} // namespace mcp_server_detail

juce::String McpStatus::endpointUrl() const
{
    const int port = boundPort > 0 ? boundPort : requestedPort;
    return "http://" + juce::String(mcp::localhostAddress) + ":" + juce::String(port) + mcp::endpointPath;
}

class McpServer::ListenerThread final : public juce::Thread {
public:
    ListenerThread(McpServer& ownerRef, std::unique_ptr<juce::StreamingSocket> socket)
        : juce::Thread("RibBit MCP Server"), owner(ownerRef), listener(std::move(socket))
    {
    }

    ~ListenerThread() override
    {
        signalThreadShouldExit();
        stopThread(3000);
        if (listener != nullptr)
            listener->close();
    }

    void closeListener()
    {
        if (listener != nullptr)
            listener->close();
    }

private:
    void run() override
    {
        while (!threadShouldExit()) {
            const int ready = listener->waitUntilReady(true, 100);
            if (threadShouldExit())
                break;
            if (ready < 0)
                break;
            if (ready == 0)
                continue;

            std::unique_ptr<juce::StreamingSocket> client(listener->waitForNextConnection());
            if (client == nullptr || threadShouldExit())
                continue;

            handleClient(*client);
            client->close();
        }
    }

    void handleClient(juce::StreamingSocket& client)
    {
        // Defense in depth: only serve loopback peers.
        if (client.getHostName() != mcp::localhostAddress)
            return;

        std::string raw;
        char chunk[4096];
        mcp::HttpParseResult parsed;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);

        while (!threadShouldExit() && std::chrono::steady_clock::now() < deadline) {
            const int ready = client.waitUntilReady(true, 50);
            if (ready < 0)
                return;
            if (ready == 0)
                continue;

            const int n = client.read(chunk, static_cast<int>(sizeof(chunk)), false);
            if (n <= 0)
                break;
            raw.append(chunk, static_cast<std::size_t>(n));

            parsed = mcp::parseHttpRequest(raw);
            if (parsed.status != mcp::HttpParseStatus::incomplete)
                break;
        }

        if (threadShouldExit())
            return;

        mcp::HttpResponse response;
        if (parsed.status == mcp::HttpParseStatus::tooLarge) {
            response = mcp_server_detail::makePlainError(413, "Payload Too Large", parsed.error);
        } else if (parsed.status != mcp::HttpParseStatus::complete) {
            response = mcp_server_detail::makePlainError(
                400, "Bad Request", parsed.error.isNotEmpty() ? parsed.error : "Incomplete request");
        } else {
            response = routeRequest(parsed.request);
        }

        const std::string wire = response.serialize().toStdString();
        mcp_server_detail::writeAll(client, wire);
    }

    mcp::HttpResponse routeRequest(const mcp::HttpRequest& request)
    {
        // DNS rebinding protection required by MCP Streamable HTTP specification.
        if (const auto host = request.headers.find("host"); host != request.headers.end()) {
            if (!mcp::isAllowedLocalhostHost(host->second))
                return mcp_server_detail::makePlainError(403, "Forbidden", "Non-localhost Host header rejected.");
        }
        if (const auto origin = request.headers.find("origin"); origin != request.headers.end()) {
            if (!mcp::isAllowedLocalhostOrigin(origin->second))
                return mcp_server_detail::makePlainError(403, "Forbidden", "Non-localhost Origin header rejected.");
        }

        if (mcp_server_detail::stripQuery(request.target) != mcp::endpointPath)
            return mcp_server_detail::makePlainError(404, "Not Found", "Unknown endpoint. Use POST /mcp.");

        if (request.method == "DELETE") {
            std::scoped_lock lock(owner.stateMutex);
            owner.sessionId.clear();
            return {.statusCode = 204,
                    .reasonPhrase = "No Content",
                    .headers = {{"Cache-Control", "no-store"}},
                    .body = {}};
        }

        if (request.method != "POST") {
            return {.statusCode = 405,
                    .reasonPhrase = "Method Not Allowed",
                    .headers = {{"Allow", "POST, DELETE"}, {"Cache-Control", "no-store"}},
                    .body = "Use POST /mcp for JSON-RPC 2.0 requests."};
        }

        const auto outcome =
            owner.dispatcher.handleMessage(request.body, [this](const juce::String& name, const juce::var& args) {
                return owner.invokeOnMessageThread(name, args);
            });

        juce::String responseSessionId;
        {
            std::scoped_lock lock(owner.stateMutex);
            if (outcome.startedSession)
                owner.sessionId = juce::Uuid().toString();
            responseSessionId = owner.sessionId;
        }

        mcp::HttpResponse reply;
        reply.statusCode = outcome.httpStatus;
        reply.reasonPhrase = outcome.httpStatus == 202 ? "Accepted" : outcome.httpStatus == 400 ? "Bad Request" : "OK";
        reply.headers["Cache-Control"] = "no-store";
        if (responseSessionId.isNotEmpty())
            reply.headers["Mcp-Session-Id"] = responseSessionId;
        if (outcome.hasBody) {
            reply.headers["Content-Type"] = "application/json; charset=utf-8";
            reply.body = juce::JSON::toString(outcome.body, true);
        }
        return reply;
    }

    McpServer& owner;
    std::unique_ptr<juce::StreamingSocket> listener;
};

McpServer::McpServer(mcp::ToolContext context, juce::PropertySet& settingsToUse)
    : toolContext(context), settings(settingsToUse), dispatcher(toolRegistry, thisBuild().version)
{
    mcp::registerAllDomains(toolRegistry);
    const int port = configuredPort();
    currentStatus = {.kind = McpStatusKind::stopped,
                     .requestedPort = port,
                     .boundPort = 0,
                     .message = "Stopped (" + juce::String(mcp::localhostAddress) + ":" + juce::String(port) + ")"};
}

McpServer::~McpServer()
{
    stopInternal(false);
}

bool McpServer::isEnabledInSettings() const
{
    return settings.getBoolValue(enabledSettingKey, false);
}

int McpServer::configuredPort() const
{
    const int stored = settings.getIntValue(portSettingKey, mcp::defaultPort);
    if (stored >= mcp::lowestUserPort && stored <= mcp::highestPort)
        return stored;
    return mcp::defaultPort;
}

void McpServer::startIfEnabled()
{
    if (isEnabledInSettings())
        startOnPort(configuredPort());
}

bool McpServer::setEnabled(bool enabled)
{
    settings.setValue(enabledSettingKey, enabled);
    if (!enabled) {
        stop();
        return true;
    }
    return startOnPort(configuredPort());
}

bool McpServer::setPort(int port)
{
    if (port < mcp::lowestUserPort || port > mcp::highestPort)
        return false;
    settings.setValue(portSettingKey, port);
    if (status().isRunning() || isEnabledInSettings())
        return startOnPort(port);

    setStatus({.kind = McpStatusKind::stopped,
               .requestedPort = port,
               .boundPort = 0,
               .message = "Stopped (" + juce::String(mcp::localhostAddress) + ":" + juce::String(port) + ")"});
    return true;
}

bool McpServer::startOnPort(int port)
{
    if (port != 0 && (port < mcp::lowestUserPort || port > mcp::highestPort)) {
        setStatus({.kind = McpStatusKind::error,
                   .requestedPort = port,
                   .boundPort = 0,
                   .message = "Port must be between " + juce::String(mcp::lowestUserPort) + " and " +
                              juce::String(mcp::highestPort) + "."});
        return false;
    }

    stopInternal(false);

    auto socket = std::make_unique<juce::StreamingSocket>();
    if (!socket->createListener(port, mcp::localhostAddress)) {
        setStatus({.kind = McpStatusKind::portConflict,
                   .requestedPort = port,
                   .boundPort = 0,
                   .message = "Port " + juce::String(port) + " is already in use or unavailable on 127.0.0.1."});
        return false;
    }

    const int actualPort = socket->getBoundPort();
    if (actualPort <= 0 || !mcp_server_detail::verifyLoopbackSocket(*socket)) {
        socket->close();
        setStatus({.kind = McpStatusKind::error,
                   .requestedPort = port,
                   .boundPort = 0,
                   .message = "Refused non-loopback socket binding."});
        return false;
    }

    {
        std::scoped_lock lock(callMutex);
        alive = std::make_shared<std::atomic<bool>>(true);
    }

    {
        std::scoped_lock lock(stateMutex);
        currentBoundAddress = mcp::localhostAddress;
        sessionId.clear();
    }

    listenerThread = std::make_unique<ListenerThread>(*this, std::move(socket));
    if (!listenerThread->startThread()) {
        listenerThread.reset();
        {
            std::scoped_lock lock(stateMutex);
            currentBoundAddress.clear();
        }
        setStatus({.kind = McpStatusKind::error,
                   .requestedPort = port,
                   .boundPort = 0,
                   .message = "Could not start MCP listener thread."});
        return false;
    }

    McpStatus runningStatus{.kind = McpStatusKind::running,
                            .requestedPort = port > 0 ? port : actualPort,
                            .boundPort = actualPort,
                            .message = {}};
    runningStatus.message = "Running on " + runningStatus.endpointUrl();
    setStatus(std::move(runningStatus));
    return true;
}

void McpServer::stop()
{
    stopInternal(true);
}

void McpServer::stopInternal(bool notify)
{
    {
        std::scoped_lock lock(callMutex);
        alive->store(false);
        if (activeCall != nullptr) {
            std::scoped_lock callLock(activeCall->mutex);
            activeCall->cancelled = true;
            activeCall->cv.notify_all();
        }
    }

    if (listenerThread != nullptr) {
        listenerThread->signalThreadShouldExit();
        listenerThread->stopThread(3000);
        listenerThread->closeListener();
        listenerThread.reset();
    }

    toolRegistry.shutdown();

    const int port = configuredPort();
    {
        std::scoped_lock lock(stateMutex);
        currentBoundAddress.clear();
        sessionId.clear();
    }
    setStatus({.kind = McpStatusKind::stopped,
               .requestedPort = port,
               .boundPort = 0,
               .message = "Stopped (" + juce::String(mcp::localhostAddress) + ":" + juce::String(port) + ")"},
              notify);
}

McpStatus McpServer::status() const
{
    std::scoped_lock lock(stateMutex);
    return currentStatus;
}

juce::String McpServer::boundAddress() const
{
    std::scoped_lock lock(stateMutex);
    return currentBoundAddress;
}

int McpServer::boundPort() const
{
    std::scoped_lock lock(stateMutex);
    return currentStatus.boundPort;
}

juce::String McpServer::clientConfigSnippet() const
{
    const auto url = status().endpointUrl();
    return "{\n"
           "  \"mcpServers\": {\n"
           "    \"ribbit\": { \"url\": \"" +
           url +
           "\" }\n"
           "  }\n"
           "}";
}

void McpServer::setStatus(McpStatus next, bool notify)
{
    {
        std::scoped_lock lock(stateMutex);
        currentStatus = std::move(next);
    }
    if (notify)
        changes.sendChangeMessage();
}

mcp::ToolCallResult McpServer::invokeOnMessageThread(const juce::String& toolName, const juce::var& arguments)
{
    if (auto* mm = juce::MessageManager::getInstanceWithoutCreating(); mm != nullptr && mm->isThisTheMessageThread())
        return toolRegistry.callTool(toolName, toolContext, arguments);

    if (juce::MessageManager::getInstanceWithoutCreating() == nullptr)
        return mcp::JsonRpcError{.code = mcp::internalErrorCode, .message = "RibBit message thread is unavailable."};

    auto call = std::make_shared<PendingCall>();
    std::shared_ptr<std::atomic<bool>> aliveToken;
    {
        std::scoped_lock lock(callMutex);
        aliveToken = alive;
        if (!aliveToken->load())
            return mcp::JsonRpcError{.code = mcp::internalErrorCode, .message = "MCP server is shutting down."};
        activeCall = call;
    }

    const bool posted = juce::MessageManager::callAsync([this, aliveToken, call, toolName, arguments] {
        mcp::ToolCallResult outcome =
            mcp::JsonRpcError{.code = mcp::internalErrorCode, .message = "MCP server stopped before handling call."};
        if (aliveToken->load()) {
            bool isCancelled = false;
            {
                std::scoped_lock lock(call->mutex);
                isCancelled = call->cancelled;
            }
            if (!isCancelled)
                outcome = toolRegistry.callTool(toolName, toolContext, arguments);
        }
        {
            std::scoped_lock lock(call->mutex);
            call->result = std::move(outcome);
            call->done = true;
        }
        call->cv.notify_all();
    });

    if (!posted) {
        std::scoped_lock lock(callMutex);
        if (activeCall == call)
            activeCall.reset();
        return mcp::JsonRpcError{.code = mcp::internalErrorCode,
                                 .message = "Could not dispatch call to message thread."};
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    std::unique_lock lock(call->mutex);
    while (!call->done && !call->cancelled && aliveToken->load()) {
        if (std::chrono::steady_clock::now() >= deadline)
            break;
        call->cv.wait_for(lock, std::chrono::milliseconds(25));
    }

    const bool finished = call->done && !call->cancelled;
    auto result = finished ? std::move(call->result)
                           : mcp::ToolCallResult{mcp::JsonRpcError{
                                 .code = mcp::internalErrorCode,
                                 .message = call->cancelled ? "MCP server stopped while handling request."
                                                            : "Timed out waiting for RibBit message thread."}};
    lock.unlock();

    {
        std::scoped_lock guard(callMutex);
        if (activeCall == call)
            activeCall.reset();
    }
    return result;
}

} // namespace iconsequence
