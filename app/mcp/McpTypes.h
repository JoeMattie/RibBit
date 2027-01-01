#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include <functional>
#include <optional>
#include <variant>

namespace iconsequence {

class Editor;
class HeardPlayhead;
class LiveEngine;
class OwnEffects;
template <typename Content>
class OwnPresetsOf;
struct Instrument;
using OwnPresets = OwnPresetsOf<Instrument>;
class SongDesk;
class Toggles;
class Workspace;

namespace mcp {

inline constexpr int defaultPort = 47192;
inline constexpr int lowestUserPort = 1024;
inline constexpr int highestPort = 65535;
inline constexpr const char* localhostAddress = "127.0.0.1";
inline constexpr const char* endpointPath = "/mcp";
inline constexpr const char* defaultProtocolVersion = "2025-03-26";

inline constexpr int parseErrorCode = -32700;
inline constexpr int invalidRequestCode = -32600;
inline constexpr int methodNotFoundCode = -32601;
inline constexpr int invalidParamsCode = -32602;
inline constexpr int internalErrorCode = -32603;

struct JsonRpcError {
    int code = invalidParamsCode;
    juce::String message;
    juce::var data;
};

struct ToolOutput {
    juce::var structured;
    juce::String text;
    bool isError = false;
};

using ToolCallResult = std::variant<ToolOutput, JsonRpcError>;

enum class ViewPanel { piano, instruments, fxShelf, automation, rack, mixer, song };

struct ViewSnapshot {
    ViewPanel activeView = ViewPanel::piano;
    bool pianoVisible = true;
    bool instrumentsOpen = false;
    bool fxShelfOpen = false;
    bool automationSide = false;
    bool rackOpen = false;
    bool mixerOpen = false;
    bool songWindowOpen = false;
    bool hasLiveUi = false;
};

// Bridge implemented by PageView so MCP view tools drive and inspect the live UI on the message thread.
class ViewControl {
public:
    virtual ~ViewControl() = default;
    virtual ViewSnapshot currentView() = 0;
    virtual bool showView(ViewPanel) = 0;
};

// Everything an MCP tool handler may inspect or mutate. Always invoked on the JUCE message thread.
struct ToolContext {
    Editor& editor;
    LiveEngine& engine;
    const HeardPlayhead& heard;
    Workspace& workspace;
    Toggles& toggles;
    SongDesk& desk;
    OwnPresets& ownPresets;
    OwnEffects& ownEffects;
    juce::PropertySet& settings;
    juce::ChangeBroadcaster& songChanges;
    juce::ChangeBroadcaster& heardChanges;
    ViewControl* viewControl = nullptr;
};

using ToolHandler = std::function<ToolCallResult(ToolContext&, const juce::var& arguments)>;

struct ToolDefinition {
    juce::String name;
    juce::String domain;
    juce::String description;
    juce::var inputSchema;
    ToolHandler handler;
};

juce::DynamicObject::Ptr makeObject();
juce::var toVar(const juce::DynamicObject::Ptr&);
juce::var makeObjectSchema(const juce::DynamicObject::Ptr& properties = makeObject(),
                           const juce::StringArray& required = {});
juce::var makeStringProperty(const juce::String& description, const juce::StringArray& enumValues = {});
juce::var makeIntegerProperty(const juce::String& description, std::optional<int> minimum = std::nullopt,
                              std::optional<int> maximum = std::nullopt);
juce::var makeBooleanProperty(const juce::String& description);

ToolCallResult invalidParams(const juce::String& message);
ToolCallResult toolError(const juce::String& message, const juce::DynamicObject::Ptr& details = nullptr);
ToolCallResult toolOk(const juce::DynamicObject::Ptr& payload);

std::optional<int> getStrictInt(const juce::NamedValueSet& args, const juce::Identifier& key, bool required,
                                juce::String& error);
std::optional<bool> getStrictBool(const juce::NamedValueSet& args, const juce::Identifier& key, bool required,
                                  juce::String& error);
std::optional<juce::String> getStrictString(const juce::NamedValueSet& args, const juce::Identifier& key, bool required,
                                            juce::String& error);

} // namespace mcp
} // namespace iconsequence
