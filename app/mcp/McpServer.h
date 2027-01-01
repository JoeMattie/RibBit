#pragma once

#include "McpJsonRpc.h"
#include "McpRegistry.h"
#include "McpTypes.h"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>

namespace iconsequence {

enum class McpStatusKind { stopped, running, portConflict, error };

struct McpStatus {
    McpStatusKind kind = McpStatusKind::stopped;
    int requestedPort = mcp::defaultPort;
    int boundPort = 0;
    juce::String message;

    bool isRunning() const { return kind == McpStatusKind::running; }
    juce::String endpointUrl() const;

    friend bool operator==(const McpStatus&, const McpStatus&) = default;
};

// Embedded local-only (127.0.0.1) Streamable HTTP MCP server.
// All RibBit state reads and mutations are marshalled safely onto the JUCE message thread.
class McpServer final {
public:
    static constexpr const char* enabledSettingKey = "mcp.enabled";
    static constexpr const char* portSettingKey = "mcp.port";

    McpServer(mcp::ToolContext context, juce::PropertySet& settings);
    ~McpServer();

    bool isEnabledInSettings() const;
    int configuredPort() const;

    // Starts the server if enabled in persisted settings.
    void startIfEnabled();

    // Persists enabled state and starts or stops the server.
    bool setEnabled(bool enabled);

    // Persists a user port (1024-65535). Restarts cleanly if currently running.
    bool setPort(int port);

    // Starts directly on `port` (0 picks an ephemeral 127.0.0.1 port, useful for tests).
    bool startOnPort(int port);
    void stop();

    McpStatus status() const;
    juce::String boundAddress() const;
    int boundPort() const;
    juce::String clientConfigSnippet() const;

    const mcp::ToolRegistry& registry() const { return toolRegistry; }
    mcp::ToolRegistry& registry() { return toolRegistry; }
    void setViewControl(mcp::ViewControl* control) { toolContext.viewControl = control; }

    juce::ChangeBroadcaster changes;

private:
    struct PendingCall {
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        bool cancelled = false;
        mcp::ToolCallResult result = mcp::JsonRpcError{.code = mcp::internalErrorCode, .message = "Cancelled"};
    };

    class ListenerThread;

    mcp::ToolCallResult invokeOnMessageThread(const juce::String& toolName, const juce::var& arguments);
    void setStatus(McpStatus next, bool notify = true);
    void stopInternal(bool notify);

    mcp::ToolContext toolContext;
    juce::PropertySet& settings;
    mcp::ToolRegistry toolRegistry;
    mcp::JsonRpcDispatcher dispatcher;

    mutable std::mutex stateMutex;
    McpStatus currentStatus;
    juce::String currentBoundAddress;
    juce::String sessionId;

    std::mutex callMutex;
    std::shared_ptr<PendingCall> activeCall;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);

    std::unique_ptr<ListenerThread> listenerThread;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(McpServer)
};

} // namespace iconsequence
