#include "TransportTools.h"
#include "InspectionTools.h"

#include "../../controls/Workspace.h"
#include "core/edit/Editor.h"
#include "core/edit/SongCommands.h"

namespace iconsequence::mcp {

void registerTransportTools(ToolRegistry& registry)
{
    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("Optional 0-based column index to start playback from.", 0));
        props->setProperty("fromStart", makeBooleanProperty("When true, jumps to step 1 of the song before playing."));

        registry.registerTool({
            .name = "play",
            .domain = "transport",
            .description =
                "Starts playback (idempotent if already playing), optionally from the start or a specific column.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto place = getStrictInt(args, "place", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto fromStart = getStrictBool(args, "fromStart", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const int orderSize = static_cast<int>(ctx.editor.song().order.size());
                if (place && (*place < 0 || *place >= orderSize))
                    return invalidParams("Argument 'place' must be between 0 and " + juce::String(orderSize - 1) + ".");

                if (fromStart.value_or(false)) {
                    ctx.workspace.backToStart();
                } else if (place) {
                    if (ctx.workspace.isPlaying())
                        ctx.workspace.goToPlace(*place);
                    else
                        ctx.workspace.showPlace(*place);
                }

                if (!ctx.workspace.isPlaying())
                    ctx.workspace.togglePlay();

                return toolOk(buildTransportPayload(ctx));
            },
        });
    }

    registry.registerTool({
        .name = "stop",
        .domain = "transport",
        .description = "Stops playback cleanly (idempotent if already stopped).",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            if (ctx.workspace.isPlaying())
                ctx.workspace.togglePlay();
            return toolOk(buildTransportPayload(ctx));
        },
    });

    {
        auto props = makeObject();
        props->setProperty("tempo", makeIntegerProperty("Tempo in BPM.", Tempo::lowest, Tempo::highest));

        registry.registerTool({
            .name = "set_tempo",
            .domain = "transport",
            .description = "Sets the song tempo in BPM (40-280) through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"tempo"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto bpm = getStrictInt(args, "tempo", true, error);
                if (!bpm)
                    return invalidParams(error);
                if (*bpm < Tempo::lowest || *bpm > Tempo::highest)
                    return invalidParams("Argument 'tempo' must be between " + juce::String(Tempo::lowest) + " and " +
                                         juce::String(Tempo::highest) + ".");

                if (!ctx.workspace.change(setTempo(Tempo{*bpm})))
                    return toolError("Could not change tempo.");

                auto payload = makeObject();
                payload->setProperty("tempo", ctx.editor.song().tempo.value());
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("shuffle",
                           makeIntegerProperty("Shuffle amount in percent.", Shuffle::lowest, Shuffle::highest));

        registry.registerTool({
            .name = "set_shuffle",
            .domain = "transport",
            .description = "Sets the song shuffle amount (0-100%) through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"shuffle"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto shuffle = getStrictInt(args, "shuffle", true, error);
                if (!shuffle)
                    return invalidParams(error);
                if (*shuffle < Shuffle::lowest || *shuffle > Shuffle::highest)
                    return invalidParams("Argument 'shuffle' must be between " + juce::String(Shuffle::lowest) +
                                         " and " + juce::String(Shuffle::highest) + ".");

                if (!ctx.workspace.change(setShuffle(Shuffle{*shuffle})))
                    return toolError("Could not change shuffle.");

                auto payload = makeObject();
                payload->setProperty("shuffle", ctx.editor.song().shuffle.value());
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("enabled", makeBooleanProperty("True to enable loop playback, false to disable."));

        registry.registerTool({
            .name = "set_loop",
            .domain = "transport",
            .description = "Turns transport looping on or off.",
            .inputSchema = makeObjectSchema(props, {"enabled"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto enabled = getStrictBool(args, "enabled", true, error);
                if (!enabled)
                    return invalidParams(error);

                ctx.workspace.setLooping(*enabled);
                return toolOk(buildTransportPayload(ctx));
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("enabled", makeBooleanProperty("True to play at half speed, false for normal speed."));

        registry.registerTool({
            .name = "set_half_speed",
            .domain = "transport",
            .description = "Turns half-speed live playback on or off.",
            .inputSchema = makeObjectSchema(props, {"enabled"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto enabled = getStrictBool(args, "enabled", true, error);
                if (!enabled)
                    return invalidParams(error);

                ctx.workspace.setHalfSpeed(*enabled);
                return toolOk(buildTransportPayload(ctx));
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("enabled",
                           makeBooleanProperty("True to enable the live metronome click, false to disable."));

        registry.registerTool({
            .name = "set_metronome",
            .domain = "transport",
            .description = "Turns the live playback metronome click on or off.",
            .inputSchema = makeObjectSchema(props, {"enabled"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto enabled = getStrictBool(args, "enabled", true, error);
                if (!enabled)
                    return invalidParams(error);

                ctx.workspace.setMetronomeOn(*enabled);
                return toolOk(buildTransportPayload(ctx));
            },
        });
    }
}

} // namespace iconsequence::mcp
