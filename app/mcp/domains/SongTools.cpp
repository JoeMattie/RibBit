#include "SongTools.h"

#include "../../controls/Workspace.h"
#include "../../files/NewProject.h"
#include "../../files/SongDesk.h"
#include "../../files/SynthRules.h"
#include "core/edit/Editor.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/storage/Disk.h"
#include "synth/instruments/ControlTable.h"

namespace iconsequence::mcp {

void registerSongTools(ToolRegistry& registry)
{
    {
        auto props = makeObject();
        props->setProperty("force", makeBooleanProperty("Discard unsaved changes when true (defaults to false)."));
        props->setProperty("name", makeStringProperty("Optional song name for the new project."));

        registry.registerTool({
            .name = "new_song",
            .domain = "song",
            .description =
                "Creates and opens a fresh RibBit project. Refuses if unsaved changes exist unless force is true.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto force = getStrictBool(args, "force", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto name = getStrictString(args, "name", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (name && name->length() > longestSongName)
                    return invalidParams("Argument 'name' must be at most " + juce::String(longestSongName) +
                                         " characters.");

                const bool unsaved = ctx.editor.hasUnsavedChanges() || ctx.desk.hasUnsavedChanges();
                if (unsaved && !force.value_or(false))
                    return toolError(
                        "Current song has unsaved changes. Call save_song first or pass force: true to discard them.");

                Song song = makeNewProject();
                if (name)
                    song.name = name->toStdString();

                const Status status = ctx.desk.openSongDirect(std::move(song));
                if (!status)
                    return toolError(juce::String::fromUTF8(status.error().message.c_str()));

                auto payload = makeObject();
                payload->setProperty("name", juce::String::fromUTF8(ctx.editor.song().name.c_str()));
                payload->setProperty("tempo", ctx.editor.song().tempo.value());
                payload->setProperty("shuffle", ctx.editor.song().shuffle.value());
                payload->setProperty("patternCount", static_cast<int>(ctx.editor.song().patterns.size()));
                payload->setProperty("instrumentCount", static_cast<int>(ctx.editor.song().instruments.size()));
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("path", makeStringProperty("Absolute or working-directory path to a .rib song file."));
        props->setProperty("force", makeBooleanProperty("Discard unsaved changes when true (defaults to false)."));

        registry.registerTool({
            .name = "open_song",
            .domain = "song",
            .description = "Opens a .rib song file from disk. Refuses if unsaved changes exist unless force is true.",
            .inputSchema = makeObjectSchema(props, {"path"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto path = getStrictString(args, "path", true, error);
                if (!path)
                    return invalidParams(error);
                if (path->trim().isEmpty())
                    return invalidParams("Argument 'path' must not be empty.");
                const auto force = getStrictBool(args, "force", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const bool unsaved = ctx.editor.hasUnsavedChanges() || ctx.desk.hasUnsavedChanges();
                if (unsaved && !force.value_or(false))
                    return toolError(
                        "Current song has unsaved changes. Call save_song first or pass force: true to discard them.");

                const juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile(*path);
                if (!file.existsAsFile())
                    return toolError("Song file does not exist: " + file.getFullPathName());
                if (file.getSize() > static_cast<juce::int64>(largestFile))
                    return toolError("Song file exceeds maximum allowed size: " + file.getFullPathName());

                const std::string text = file.loadFileAsString().toStdString();
                auto opened = songFromText(text, soundRulesOf(controlTable()));
                if (!opened)
                    return toolError("Could not parse song file: " +
                                     juce::String::fromUTF8(opened.error().message.c_str()));

                const Status status = ctx.desk.openSongDirect(std::move(opened.value().song), file, checksumOf(text));
                if (!status)
                    return toolError(juce::String::fromUTF8(status.error().message.c_str()));

                auto payload = makeObject();
                payload->setProperty("path", file.getFullPathName());
                payload->setProperty("name", juce::String::fromUTF8(ctx.editor.song().name.c_str()));
                payload->setProperty("tempo", ctx.editor.song().tempo.value());
                payload->setProperty("shuffle", ctx.editor.song().shuffle.value());
                payload->setProperty("patternCount", static_cast<int>(ctx.editor.song().patterns.size()));
                payload->setProperty("instrumentCount", static_cast<int>(ctx.editor.song().instruments.size()));
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty(
            "path", makeStringProperty("Optional target .rib file path. Uses the current song file when omitted."));

        registry.registerTool({
            .name = "save_song",
            .domain = "song",
            .description = "Saves the open song atomically to disk at the given path or its current file path.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto path = getStrictString(args, "path", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                if (path && path->trim().isEmpty())
                    return invalidParams("Argument 'path' must not be empty.");

                const juce::File target =
                    path ? juce::File::getCurrentWorkingDirectory().getChildFile(*path) : ctx.desk.file();
                if (target == juce::File{})
                    return toolError("Current song has no file path yet. Provide a 'path' argument.");

                const juce::File parent = target.getParentDirectory();
                if (parent != juce::File{} && !parent.exists() && !parent.createDirectory().wasOk())
                    return toolError("Could not create parent folder: " + parent.getFullPathName());

                const auto serialized = songToText(ctx.editor.song(), soundRulesOf(controlTable()));
                if (!serialized)
                    return toolError("Could not serialize song: " +
                                     juce::String::fromUTF8(serialized.error().message.c_str()));

                const std::string& text = serialized.value();
                juce::TemporaryFile temp{target};
                {
                    auto stream = temp.getFile().createOutputStream();
                    if (stream == nullptr || !stream->write(text.data(), text.size()))
                        return toolError("Could not write temporary file for: " + target.getFullPathName());
                    stream->flush();
                }
                if (!temp.overwriteTargetFileWithTemporary())
                    return toolError("Could not replace target file: " + target.getFullPathName());

                ctx.desk.markSavedTo(target, checksumOf(text));

                auto payload = makeObject();
                payload->setProperty("saved", true);
                payload->setProperty("path", target.getFullPathName());
                payload->setProperty("bytes", static_cast<juce::int64>(text.size()));
                payload->setProperty("hasUnsavedChanges", false);
                return toolOk(payload);
            },
        });
    }

    registry.registerTool({
        .name = "undo",
        .domain = "song",
        .description = "Undoes the most recent edit on the RibBit Undo stack.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            const bool hadUndo = ctx.editor.canUndo();
            if (hadUndo)
                ctx.workspace.undo();

            auto payload = makeObject();
            payload->setProperty("undone", hadUndo);
            payload->setProperty("canUndo", ctx.editor.canUndo());
            payload->setProperty("canRedo", ctx.editor.canRedo());
            payload->setProperty("tempo", ctx.editor.song().tempo.value());
            payload->setProperty("shuffle", ctx.editor.song().shuffle.value());
            if (!hadUndo)
                payload->setProperty("message", "Nothing to undo.");
            return toolOk(payload);
        },
    });

    registry.registerTool({
        .name = "redo",
        .domain = "song",
        .description = "Redoes the most recently undone edit on the RibBit Undo stack.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            const bool hadRedo = ctx.editor.canRedo();
            if (hadRedo)
                ctx.workspace.redo();

            auto payload = makeObject();
            payload->setProperty("redone", hadRedo);
            payload->setProperty("canUndo", ctx.editor.canUndo());
            payload->setProperty("canRedo", ctx.editor.canRedo());
            payload->setProperty("tempo", ctx.editor.song().tempo.value());
            payload->setProperty("shuffle", ctx.editor.song().shuffle.value());
            if (!hadRedo)
                payload->setProperty("message", "Nothing to redo.");
            return toolOk(payload);
        },
    });
}

} // namespace iconsequence::mcp
