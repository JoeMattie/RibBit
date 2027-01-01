#include "InstrumentsTools.h"

#include "../../controls/Workspace.h"
#include "../../files/SynthRules.h"
#include "../../synth/NamesInList.h"
#include "../../synth/OwnPresets.h"
#include "../../synth/OwnWaves.h"
#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/model/DrawnWave.h"
#include "core/model/Instrument.h"
#include "core/model/Song.h"
#include "core/support/Text.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/storage/FileNames.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Factory.h"
#include "synth/instruments/Presets.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence::mcp {

namespace instruments_detail {

constexpr bool isEditableControl(const ControlInfo& info)
{
    return info.control != Control::arpeggio1 && info.control != Control::chord && info.control != Control::roll;
}

juce::var makeNumberProperty(const juce::String& description, std::optional<double> minimum = std::nullopt,
                             std::optional<double> maximum = std::nullopt)
{
    auto prop = makeObject();
    prop->setProperty("type", "number");
    prop->setProperty("description", description);
    if (minimum)
        prop->setProperty("minimum", *minimum);
    if (maximum)
        prop->setProperty("maximum", *maximum);
    return toVar(prop);
}

juce::var makeControlSchemaProperty(const ControlInfo& info)
{
    const juce::String desc = juce::String::fromUTF8(info.explanation.data(), static_cast<int>(info.explanation.size()));
    if (info.scale == ControlScale::choice) {
        juce::StringArray allowed;
        for (const auto& choice : info.choices)
            allowed.add(juce::String::fromUTF8(choice.id.data(), static_cast<int>(choice.id.size())));
        return makeStringProperty(desc, allowed);
    }
    if (canBeOff(info)) {
        auto prop = makeObject();
        juce::Array<juce::var> oneOf;
        auto numSchema = makeObject();
        numSchema->setProperty("type", info.scale == ControlScale::whole ? "integer" : "number");
        numSchema->setProperty("minimum", lowestNumber(info));
        numSchema->setProperty("maximum", highestNumber(info));
        oneOf.add(toVar(numSchema));
        auto offSchema = makeObject();
        offSchema->setProperty("type", "string");
        juce::Array<juce::var> offEnum;
        offEnum.add("off");
        offSchema->setProperty("enum", offEnum);
        oneOf.add(toVar(offSchema));
        prop->setProperty("description", desc + " Use 'off' to disable.");
        prop->setProperty("oneOf", oneOf);
        return toVar(prop);
    }
    if (info.scale == ControlScale::whole)
        return makeIntegerProperty(desc, static_cast<int>(lowestNumber(info)), static_cast<int>(highestNumber(info)));
    return makeNumberProperty(desc, lowestNumber(info), highestNumber(info));
}

juce::var makeColourProperty()
{
    auto rgbProps = makeObject();
    rgbProps->setProperty("red", makeIntegerProperty("Red channel (0-255).", 0, 255));
    rgbProps->setProperty("green", makeIntegerProperty("Green channel (0-255).", 0, 255));
    rgbProps->setProperty("blue", makeIntegerProperty("Blue channel (0-255).", 0, 255));

    auto objSchema = makeObject();
    objSchema->setProperty("type", "object");
    objSchema->setProperty("properties", toVar(rgbProps));
    juce::Array<juce::var> req;
    req.add("red");
    req.add("green");
    req.add("blue");
    objSchema->setProperty("required", req);
    objSchema->setProperty("additionalProperties", false);

    auto nullSchema = makeObject();
    nullSchema->setProperty("type", "null");

    juce::Array<juce::var> oneOf;
    oneOf.add(toVar(objSchema));
    oneOf.add(toVar(nullSchema));

    auto prop = makeObject();
    prop->setProperty("description", "Custom RGB slot colour, or null to restore the default slot colour.");
    prop->setProperty("oneOf", oneOf);
    return toVar(prop);
}

juce::String controlId(const ControlInfo& info)
{
    return juce::String::fromUTF8(info.id.data(), static_cast<int>(info.id.size()));
}

const char* scaleName(ControlScale scale)
{
    switch (scale) {
    case ControlScale::linear:
        return "linear";
    case ControlScale::logarithmic:
        return "logarithmic";
    case ControlScale::squared:
        return "squared";
    case ControlScale::cubed:
        return "cubed";
    case ControlScale::whole:
        return "whole";
    case ControlScale::stops:
        return "stops";
    case ControlScale::choice:
        return "choice";
    }
    return "linear";
}

juce::var controlValueToJson(const ControlInfo& info, const ControlValues& settings)
{
    double resolved = info.defaultValue;
    if (const auto found = settings.find(std::string(info.id)); found != settings.end()) {
        if (const auto parsed = valueFrom(info, found->second))
            resolved = *parsed;
    }

    if (info.scale == ControlScale::choice) {
        const auto idx = static_cast<std::size_t>(std::clamp(std::lround(resolved), 0L,
                                                             static_cast<long>(info.choices.size() - 1)));
        const auto id = info.choices[idx].id;
        return juce::String::fromUTF8(id.data(), static_cast<int>(id.size()));
    }
    if (isOff(info, resolved))
        return juce::String("off");
    if (info.scale == ControlScale::whole)
        return static_cast<int>(std::lround(resolved));
    return resolved;
}

std::optional<ControlValue> parseControlValue(const ControlInfo& info, const juce::var& value, juce::String& error)
{
    const juce::String id = controlId(info);
    if (info.scale == ControlScale::choice) {
        if (!value.isString()) {
            error = "Control '" + id + "' must be a choice string.";
            return std::nullopt;
        }
        const std::string chosen = value.toString().toStdString();
        const auto found = std::ranges::find(info.choices, chosen, &ControlChoice::id);
        if (found == info.choices.end()) {
            juce::StringArray valid;
            for (const auto& c : info.choices)
                valid.add(juce::String::fromUTF8(c.id.data(), static_cast<int>(c.id.size())));
            error = "Invalid choice '" + value.toString() + "' for control '" + id +
                    "'. Valid choices: " + valid.joinIntoString(", ") + ".";
            return std::nullopt;
        }
        return ControlValue{chosen};
    }

    if (canBeOff(info) && value.isString()) {
        if (value.toString() == "off")
            return ControlValue{std::string("off")};
        error = "Control '" + id + "' must be a number between " + juce::String(lowestNumber(info)) + " and " +
                juce::String(highestNumber(info)) + ", or 'off'.";
        return std::nullopt;
    }

    if (value.isBool() || (!value.isInt() && !value.isInt64() && !value.isDouble())) {
        error = "Control '" + id + "' must be a " + (info.scale == ControlScale::whole ? "whole number" : "number") +
                (canBeOff(info) ? " or 'off'" : "") + ".";
        return std::nullopt;
    }

    const double num = static_cast<double>(value);
    if (!std::isfinite(num)) {
        error = "Control '" + id + "' must be a finite number.";
        return std::nullopt;
    }
    if (info.scale == ControlScale::whole && (!value.isInt() && !value.isInt64())) {
        error = "Control '" + id + "' must be an integer.";
        return std::nullopt;
    }

    const double lo = lowestNumber(info);
    const double hi = highestNumber(info);
    if (num < lo || num > hi) {
        error = "Control '" + id + "' must be between " + juce::String(lo) + " and " + juce::String(hi) + ".";
        return std::nullopt;
    }
    return ControlValue{num};
}

std::optional<InstrumentNumber> resolveInstrumentArg(const ToolContext& ctx, const juce::NamedValueSet& args,
                                                     bool required, juce::String& error)
{
    const auto explicitNum = getStrictInt(args, "instrument", required, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const int count = static_cast<int>(ctx.editor.song().instruments.size());
    const int target = explicitNum ? *explicitNum : ctx.workspace.instrument().value();
    if (target < InstrumentNumber::lowest || target > count) {
        error = "Argument 'instrument' must be between 1 and " + juce::String(count) + ".";
        return std::nullopt;
    }
    return InstrumentNumber{target};
}

std::optional<int> resolveOscillatorArg(const juce::NamedValueSet& args, bool required, juce::String& error)
{
    const auto osc = getStrictInt(args, "oscillator", required, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const int value = osc.value_or(1);
    if (value < 1 || value > static_cast<int>(mostOscillators)) {
        error = "Argument 'oscillator' must be between 1 and " + juce::String(static_cast<int>(mostOscillators)) + ".";
        return std::nullopt;
    }
    return value;
}

bool validateInstrumentName(const juce::String& raw, std::string& outTrimmed, juce::String& error)
{
    const juce::String trimmed = raw.trim();
    if (trimmed.isEmpty()) {
        error = "Instrument name must not be empty.";
        return false;
    }
    const std::string utf8 = trimmed.toStdString();
    if (characterCount(utf8) > longestInstrumentName) {
        error = "Instrument name must be at most " + juce::String(longestInstrumentName) + " characters.";
        return false;
    }
    outTrimmed = utf8;
    return true;
}

bool rejectUnknownArgs(const juce::NamedValueSet& args, std::initializer_list<const char*> allowed, juce::String& error)
{
    for (int i = 0; i < args.size(); ++i) {
        const juce::String key = args.getName(i).toString();
        const bool isAllowed =
            std::ranges::any_of(allowed, [&](const char* name) { return key == name; });
        if (!isAllowed) {
            error = "Unknown argument '" + key + "'.";
            return false;
        }
    }
    return true;
}

bool hasControlChars(const juce::String& text)
{
    const std::string utf8 = text.toStdString();
    return std::ranges::any_of(utf8, [](char ch) {
        const auto byte = static_cast<unsigned char>(ch);
        return byte < 0x20 || byte == 0x7f;
    });
}

bool validateSafePresetOrFolderName(const juce::String& raw, const juce::String& label, std::string& outTrimmed,
                                    juce::String& error)
{
    if (hasControlChars(raw)) {
        error = label + " must not contain control characters.";
        return false;
    }
    if (raw.containsChar('/') || raw.containsChar('\\') || raw.contains("..")) {
        error = label + " must not contain path separators or traversal sequences.";
        return false;
    }
    const juce::String trimmed = raw.trim();
    if (trimmed.isEmpty()) {
        error = label + " must not be empty.";
        return false;
    }
    const std::string utf8 = trimmed.toStdString();
    if (characterCount(utf8) > longestInstrumentName) {
        error = label + " must be at most " + juce::String(longestInstrumentName) + " characters.";
        return false;
    }
    if (trimmed.startsWithChar('.')) {
        error = label + " must not start with a dot.";
        return false;
    }
    if (const auto problem = iconsequence::problemWithName(utf8)) {
        switch (*problem) {
        case NameProblem::forbiddenSign:
            error = label + " contains forbidden filename characters.";
            break;
        case NameProblem::badEnd:
            error = label + " must not end with a dot or space.";
            break;
        case NameProblem::reserved:
            error = label + " uses a reserved system name.";
            break;
        case NameProblem::hiddenOnMac:
            error = label + " must not begin with '._'.";
            break;
        case NameProblem::tooLong:
            error = label + " is too long.";
            break;
        case NameProblem::empty:
            error = label + " must not be empty.";
            break;
        }
        return false;
    }
    outTrimmed = utf8;
    return true;
}

bool validateSafeUserFolder(const juce::String& raw, std::string& outDiskFolder, juce::String& error)
{
    const juce::String trimmed = raw.trim();
    if (trimmed.isEmpty() || isSameName(trimmed.toStdString(), wordsForSounds.mainFolder)) {
        outDiskFolder.clear();
        return true;
    }
    std::string validated;
    if (!validateSafePresetOrFolderName(raw, "Folder name", validated, error))
        return false;
    if (isFolderOfWaves(validated)) {
        error = "Folder name 'Waves' is reserved by RibBit for drawn waveforms.";
        return false;
    }
    if (isSameName(validated, "Defaults") || isSameName(validated, thisSong)) {
        error = "Folder name '" + juce::String::fromUTF8(validated.c_str()) + "' is reserved by RibBit.";
        return false;
    }
    outDiskFolder = std::move(validated);
    return true;
}

juce::DynamicObject::Ptr buildColourPayload(const std::optional<OwnColour>& colour)
{
    if (!colour)
        return nullptr;
    auto obj = makeObject();
    obj->setProperty("red", static_cast<int>(colour->red));
    obj->setProperty("green", static_cast<int>(colour->green));
    obj->setProperty("blue", static_cast<int>(colour->blue));
    return obj;
}

juce::DynamicObject::Ptr buildWholeSoundPayload(const Instrument& inst)
{
    auto whole = makeObject();
    for (const auto& info : controlTable()) {
        if (info.ofWholeSound && isEditableControl(info))
            whole->setProperty(controlId(info), controlValueToJson(info, inst.controls));
    }
    return whole;
}

juce::DynamicObject::Ptr buildOscillatorPayload(const Instrument& inst, int oscillatorNumber,
                                                bool includeDrawnWavePoints)
{
    const auto oscIndex = static_cast<std::size_t>(oscillatorNumber - 1);
    const ControlValues& settings = settingsOf(inst, oscIndex);
    const bool initialized = oscillatorNumber == 1 || !settings.empty();
    const bool enabled = oscillatorNumber == 1 || isOn(settings);

    auto controls = makeObject();
    for (const auto& info : controlTable()) {
        if (!info.ofWholeSound && isEditableControl(info))
            controls->setProperty(controlId(info), controlValueToJson(info, settings));
    }

    auto oscObj = makeObject();
    oscObj->setProperty("oscillator", oscillatorNumber);
    oscObj->setProperty("enabled", enabled);
    oscObj->setProperty("initialized", initialized);
    oscObj->setProperty("controls", toVar(controls));

    const DrawnWave* drawn = drawnWaveIn(settings);
    oscObj->setProperty("hasDrawnWave", drawn != nullptr);
    oscObj->setProperty("drawnWaveName", drawn != nullptr ? juce::String::fromUTF8(drawn->name.c_str()) : juce::String{});
    oscObj->setProperty("drawnWavePointCount", drawn != nullptr ? static_cast<int>(drawn->points.size()) : 0);
    if (includeDrawnWavePoints) {
        juce::Array<juce::var> pts;
        if (drawn != nullptr) {
            for (const std::int16_t p : drawn->points)
                pts.add(static_cast<int>(p));
        }
        oscObj->setProperty("drawnWavePoints", pts);
    }
    return oscObj;
}

juce::DynamicObject::Ptr buildInstrumentPayload(const ToolContext& ctx, InstrumentNumber number,
                                                bool includeDrawnWavePoints)
{
    const auto& inst = *ctx.editor.song().findInstrument(number);
    auto payload = makeObject();
    payload->setProperty("number", number.value());
    payload->setProperty("name", juce::String::fromUTF8(inst.name.c_str()));
    payload->setProperty("isDrum", inst.isDrum);
    payload->setProperty("synthVersion", inst.synthVersion.value());
    payload->setProperty("selected", ctx.workspace.instrument() == number);
    if (const auto colourObj = buildColourPayload(inst.colour))
        payload->setProperty("colour", toVar(colourObj));
    else
        payload->setProperty("colour", juce::var());
    payload->setProperty("wholeSound", toVar(buildWholeSoundPayload(inst)));

    juce::Array<juce::var> oscs;
    for (int osc = 1; osc <= static_cast<int>(mostOscillators); ++osc)
        oscs.add(toVar(buildOscillatorPayload(inst, osc, includeDrawnWavePoints)));
    payload->setProperty("oscillators", oscs);
    return payload;
}

bool matchesQuery(const juce::String& name, const juce::String& purpose, const juce::String& query)
{
    if (query.isEmpty())
        return true;
    return name.containsIgnoreCase(query) || purpose.containsIgnoreCase(query);
}

struct ResolvedPreset {
    juce::String source;
    juce::String folder;
    const Instrument* sound = nullptr;
};

bool isKnownFactoryFolder(const std::string& folder)
{
    return std::ranges::any_of(factoryFolders(), [&](const FactoryFolder& f) { return isSameName(f.name, folder); });
}

juce::String factoryFolderNamesList()
{
    juce::StringArray names;
    for (const auto& f : factoryFolders())
        names.add(f.name);
    return names.joinIntoString(", ");
}

} // namespace instruments_detail

void registerInstrumentsTools(ToolRegistry& registry)
{
    using namespace instruments_detail;

    {
        auto props = makeObject();
        props->setProperty("instrument",
                           makeIntegerProperty("Optional 1-based instrument number (defaults to selected instrument).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));
        props->setProperty("includeDrawnWavePoints",
                           makeBooleanProperty("Include drawn waveform point arrays for each oscillator (default false)."));

        registry.registerTool({
            .name = "get_instrument",
            .domain = "instruments",
            .description =
                "Returns complete details for one instrument: name, drum flag, colour, whole-sound controls, and all 4 oscillators.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"instrument", "includeDrawnWavePoints"}, error))
                    return invalidParams(error);
                const auto instNum = resolveInstrumentArg(ctx, args, false, error);
                if (!instNum)
                    return invalidParams(error);
                const auto includePoints = getStrictBool(args, "includeDrawnWavePoints", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                return toolOk(buildInstrumentPayload(ctx, *instNum, includePoints.value_or(false)));
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("instrument",
                           makeIntegerProperty("1-based instrument number to select.", InstrumentNumber::lowest,
                                               InstrumentNumber::highest));

        registry.registerTool({
            .name = "select_instrument",
            .domain = "instruments",
            .description = "Selects an existing instrument slot as the active instrument in RibBit.",
            .inputSchema = makeObjectSchema(props, {"instrument"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"instrument"}, error))
                    return invalidParams(error);
                const auto instNum = resolveInstrumentArg(ctx, args, true, error);
                if (!instNum)
                    return invalidParams(error);
                if (ctx.editor.song().trackLock && instNum->value() > trackCount)
                    return invalidParams("In Track Lock mode, selectable instruments are 1 to " +
                                         juce::String(trackCount) + ".");

                ctx.workspace.setInstrument(*instNum);
                const auto& inst = *ctx.editor.song().findInstrument(*instNum);
                auto payload = makeObject();
                payload->setProperty("selectedInstrument", ctx.workspace.instrument().value());
                payload->setProperty("name", juce::String::fromUTF8(inst.name.c_str()));
                payload->setProperty("isDrum", inst.isDrum);
                payload->setProperty("trackLock", ctx.editor.song().trackLock);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("name", makeStringProperty("Optional instrument name (1-40 characters)."));
        props->setProperty("isDrum", makeBooleanProperty("Mark the new instrument as a drum sound (default false)."));
        props->setProperty("select", makeBooleanProperty("Select the newly created instrument (default true)."));

        registry.registerTool({
            .name = "create_instrument",
            .domain = "instruments",
            .description = "Appends a new instrument slot (up to 99) through the Undo stack.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"name", "isDrum", "select"}, error))
                    return invalidParams(error);
                const auto rawName = getStrictString(args, "name", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto isDrum = getStrictBool(args, "isDrum", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto select = getStrictBool(args, "select", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const int currentCount = static_cast<int>(ctx.editor.song().instruments.size());
                std::string finalName = "Instrument " + std::to_string(currentCount + 1);
                if (rawName && !validateInstrumentName(*rawName, finalName, error))
                    return invalidParams(error);

                if (ctx.editor.song().trackLock)
                    return toolError("Turn off Track Lock to add new instruments.");
                if (currentCount >= InstrumentNumber::highest)
                    return toolError("Song already has the maximum of " + juce::String(InstrumentNumber::highest) +
                                     " instruments.");

                Instrument inst;
                inst.name = finalName;
                inst.isDrum = isDrum.value_or(false);

                const Command cmd = addInstrument(std::move(inst));
                if (const Status allowed = ctx.editor.check(cmd); !allowed)
                    return toolError(juce::String::fromUTF8(allowed.error().message.c_str()));
                if (!ctx.workspace.change(cmd))
                    return toolError("Could not create instrument.");

                const InstrumentNumber newNumber{static_cast<int>(ctx.editor.song().instruments.size())};
                if (select.value_or(true))
                    ctx.workspace.setInstrument(newNumber);

                auto payload = makeObject();
                payload->setProperty("number", newNumber.value());
                payload->setProperty("name", juce::String::fromUTF8(finalName.c_str()));
                payload->setProperty("isDrum", isDrum.value_or(false));
                payload->setProperty("instrumentCount", static_cast<int>(ctx.editor.song().instruments.size()));
                payload->setProperty("selectedInstrument", ctx.workspace.instrument().value());
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("instrument",
                           makeIntegerProperty("1-based instrument number to rename.", InstrumentNumber::lowest,
                                               InstrumentNumber::highest));
        props->setProperty("name", makeStringProperty("New instrument name (1-40 characters)."));

        registry.registerTool({
            .name = "rename_instrument",
            .domain = "instruments",
            .description = "Renames an existing instrument (1-40 characters) through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"instrument", "name"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"instrument", "name"}, error))
                    return invalidParams(error);
                const auto instNum = resolveInstrumentArg(ctx, args, true, error);
                if (!instNum)
                    return invalidParams(error);
                const auto rawName = getStrictString(args, "name", true, error);
                if (!rawName)
                    return invalidParams(error);
                std::string trimmedName;
                if (!validateInstrumentName(*rawName, trimmedName, error))
                    return invalidParams(error);

                const Command cmd = renameInstrument(*instNum, trimmedName);
                if (const Status allowed = ctx.editor.check(cmd); !allowed)
                    return toolError(juce::String::fromUTF8(allowed.error().message.c_str()));
                if (!ctx.workspace.change(cmd))
                    return toolError("Could not rename instrument.");

                auto payload = makeObject();
                payload->setProperty("number", instNum->value());
                payload->setProperty("name", juce::String::fromUTF8(trimmedName.c_str()));
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("source",
                           makeIntegerProperty("1-based source instrument number to copy from.",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));
        props->setProperty("target",
                           makeIntegerProperty("Optional 1-based target slot to overwrite (appends a new slot if omitted).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));
        props->setProperty("name", makeStringProperty("Optional name for the copied instrument (1-40 characters)."));
        props->setProperty("select",
                           makeBooleanProperty("Select the destination slot (defaults to true when creating a new slot)."));

        registry.registerTool({
            .name = "copy_instrument",
            .domain = "instruments",
            .description =
                "Copies an instrument's sound into a new slot or replaces an existing target slot through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"source"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"source", "target", "name", "select"}, error))
                    return invalidParams(error);
                const auto sourceNum = getStrictInt(args, "source", true, error);
                if (!sourceNum)
                    return invalidParams(error);
                const auto targetArg = getStrictInt(args, "target", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto rawName = getStrictString(args, "name", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto selectArg = getStrictBool(args, "select", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const int count = static_cast<int>(ctx.editor.song().instruments.size());
                if (*sourceNum < InstrumentNumber::lowest || *sourceNum > count)
                    return invalidParams("Argument 'source' must be between 1 and " + juce::String(count) + ".");
                if (targetArg && (*targetArg < InstrumentNumber::lowest || *targetArg > count))
                    return invalidParams("Argument 'target' must be between 1 and " + juce::String(count) + ".");

                Instrument copy = *ctx.editor.song().findInstrument(InstrumentNumber{*sourceNum});
                if (rawName) {
                    std::string customName;
                    if (!validateInstrumentName(*rawName, customName, error))
                        return invalidParams(error);
                    copy.name = std::move(customName);
                }

                InstrumentNumber destNumber{1};
                if (!targetArg) {
                    if (ctx.editor.song().trackLock)
                        return toolError("Turn off Track Lock to append a copied instrument; pass 'target' to overwrite a slot.");
                    if (count >= InstrumentNumber::highest)
                        return toolError("Song already has the maximum of " + juce::String(InstrumentNumber::highest) +
                                         " instruments.");
                    const Command cmd = addInstrument(std::move(copy));
                    if (const Status allowed = ctx.editor.check(cmd); !allowed)
                        return toolError(juce::String::fromUTF8(allowed.error().message.c_str()));
                    if (!ctx.workspace.change(cmd))
                        return toolError("Could not copy instrument.");
                    destNumber = InstrumentNumber{static_cast<int>(ctx.editor.song().instruments.size())};
                } else {
                    destNumber = InstrumentNumber{*targetArg};
                    const Command cmd = replaceInstrument(destNumber, std::move(copy));
                    if (const Status allowed = ctx.editor.check(cmd); !allowed)
                        return toolError(juce::String::fromUTF8(allowed.error().message.c_str()));
                    if (!ctx.workspace.change(cmd))
                        return toolError("Could not copy instrument onto target slot.");
                }

                const bool shouldSelect = selectArg.value_or(!targetArg.has_value());
                if (shouldSelect && (!ctx.editor.song().trackLock || destNumber.value() <= trackCount))
                    ctx.workspace.setInstrument(destNumber);

                const auto& dest = *ctx.editor.song().findInstrument(destNumber);
                auto payload = makeObject();
                payload->setProperty("source", *sourceNum);
                payload->setProperty("target", destNumber.value());
                payload->setProperty("name", juce::String::fromUTF8(dest.name.c_str()));
                payload->setProperty("instrumentCount", static_cast<int>(ctx.editor.song().instruments.size()));
                payload->setProperty("selectedInstrument", ctx.workspace.instrument().value());
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("instrument",
                           makeIntegerProperty("1-based instrument number to delete (must be the last instrument slot).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));

        registry.registerTool({
            .name = "delete_instrument",
            .domain = "instruments",
            .description =
                "Deletes the last instrument slot through the Undo stack. RibBit forbids removing earlier slots or leaving zero instruments (16 in Track Lock mode).",
            .inputSchema = makeObjectSchema(props, {"instrument"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"instrument"}, error))
                    return invalidParams(error);
                const auto instNum = resolveInstrumentArg(ctx, args, true, error);
                if (!instNum)
                    return invalidParams(error);

                const Command cmd = removeInstrument(*instNum);
                if (const Status allowed = ctx.editor.check(cmd); !allowed)
                    return toolError(juce::String::fromUTF8(allowed.error().message.c_str()));
                if (!ctx.workspace.change(cmd))
                    return toolError("Could not delete instrument.");

                const int newCount = static_cast<int>(ctx.editor.song().instruments.size());
                if (ctx.workspace.instrument().value() > newCount)
                    ctx.workspace.setInstrument(InstrumentNumber{newCount});

                auto payload = makeObject();
                payload->setProperty("deleted", instNum->value());
                payload->setProperty("instrumentCount", newCount);
                payload->setProperty("selectedInstrument", ctx.workspace.instrument().value());
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("instrument",
                           makeIntegerProperty("Optional 1-based instrument number (defaults to selected instrument).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));
        props->setProperty("isDrum", makeBooleanProperty("Mark this instrument as a drum sound."));
        props->setProperty("colour", makeColourProperty());
        for (const auto& info : controlTable()) {
            if (info.ofWholeSound && isEditableControl(info))
                props->setProperty(controlId(info), makeControlSchemaProperty(info));
        }

        registry.registerTool({
            .name = "set_instrument_params",
            .domain = "instruments",
            .description =
                "Sets instrument-level parameters (isDrum, glide_time, sound_volume, arpeggiator settings, colour) in one Undo step.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto instNum = resolveInstrumentArg(ctx, args, false, error);
                if (!instNum)
                    return invalidParams(error);

                std::optional<bool> newDrum;
                bool hasColourUpdate = false;
                std::optional<OwnColour> newColour;
                std::vector<std::pair<std::string, ControlValue>> controlUpdates;

                for (int i = 0; i < args.size(); ++i) {
                    const juce::String key = args.getName(i).toString();
                    const juce::var& val = args.getValueAt(i);
                    if (key == "instrument")
                        continue;
                    if (key == "isDrum") {
                        if (!val.isBool())
                            return invalidParams("Argument 'isDrum' must be a boolean.");
                        newDrum = static_cast<bool>(val);
                        continue;
                    }
                    if (key == "colour") {
                        hasColourUpdate = true;
                        if (val.isVoid()) {
                            newColour.reset();
                            continue;
                        }
                        const auto* colourObj = val.getDynamicObject();
                        if (colourObj == nullptr)
                            return invalidParams("Argument 'colour' must be an RGB object or null.");
                        const auto& cProps = colourObj->getProperties();
                        for (int k = 0; k < cProps.size(); ++k) {
                            const auto cKey = cProps.getName(k).toString();
                            if (cKey != "red" && cKey != "green" && cKey != "blue")
                                return invalidParams("Unknown key '" + cKey + "' in argument 'colour'.");
                        }
                        const auto r = getStrictInt(cProps, "red", true, error);
                        if (!r)
                            return invalidParams(error);
                        const auto g = getStrictInt(cProps, "green", true, error);
                        if (!g)
                            return invalidParams(error);
                        const auto b = getStrictInt(cProps, "blue", true, error);
                        if (!b)
                            return invalidParams(error);
                        if (*r < 0 || *r > 255 || *g < 0 || *g > 255 || *b < 0 || *b > 255)
                            return invalidParams("Colour channels 'red', 'green', and 'blue' must be between 0 and 255.");
                        newColour = OwnColour{static_cast<std::uint8_t>(*r), static_cast<std::uint8_t>(*g),
                                              static_cast<std::uint8_t>(*b)};
                        continue;
                    }

                    const auto foundControl = findControl(key.toStdString());
                    if (!foundControl || !controlInfo(*foundControl).ofWholeSound ||
                        !isEditableControl(controlInfo(*foundControl)))
                        return invalidParams("Unknown instrument-level parameter '" + key + "'.");

                    const auto parsedVal = parseControlValue(controlInfo(*foundControl), val, error);
                    if (!parsedVal)
                        return invalidParams(error);
                    controlUpdates.emplace_back(key.toStdString(), *parsedVal);
                }

                if (!newDrum && !hasColourUpdate && controlUpdates.empty())
                    return invalidParams("Provide at least one instrument-level parameter to update.");

                const Command cmd{
                    "Instrument settings", std::nullopt,
                    [number = *instNum, newDrum, hasColourUpdate, newColour,
                     updates = std::move(controlUpdates)](Song& song) -> Status {
                        if (!song.findInstrument(number))
                            return Error{ErrorKind::refused, "There is no such instrument."};
                        Instrument& inst = song.instruments.at(static_cast<std::size_t>(number.value() - 1));
                        if (newDrum)
                            inst.isDrum = *newDrum;
                        if (hasColourUpdate)
                            inst.colour = newColour;
                        for (const auto& [id, value] : updates)
                            inst.controls[id] = value;
                        return Done{};
                    }};

                if (const Status allowed = ctx.editor.check(cmd); !allowed)
                    return toolError(juce::String::fromUTF8(allowed.error().message.c_str()));
                if (!ctx.workspace.change(cmd))
                    return toolError("Could not update instrument parameters.");

                const auto& updated = *ctx.editor.song().findInstrument(*instNum);
                auto payload = makeObject();
                payload->setProperty("number", instNum->value());
                payload->setProperty("name", juce::String::fromUTF8(updated.name.c_str()));
                payload->setProperty("isDrum", updated.isDrum);
                if (const auto colourObj = buildColourPayload(updated.colour))
                    payload->setProperty("colour", toVar(colourObj));
                else
                    payload->setProperty("colour", juce::var());
                payload->setProperty("wholeSound", toVar(buildWholeSoundPayload(updated)));
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto paramProps = makeObject();
        for (const auto& info : controlTable()) {
            if (!info.ofWholeSound && isEditableControl(info))
                paramProps->setProperty(controlId(info), makeControlSchemaProperty(info));
        }

        auto props = makeObject();
        props->setProperty("instrument",
                           makeIntegerProperty("Optional 1-based instrument number (defaults to selected instrument).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));
        props->setProperty("oscillator",
                           makeIntegerProperty("1-based oscillator number (1-4).", 1,
                                               static_cast<int>(mostOscillators)));
        props->setProperty("enabled",
                           makeBooleanProperty("Enable or disable oscillator 2-4 (oscillator 1 is always enabled)."));
        props->setProperty("params", makeObjectSchema(paramProps));

        registry.registerTool({
            .name = "set_oscillator_params",
            .domain = "instruments",
            .description =
                "Enables/disables an oscillator (2-4) and/or sets per-oscillator synth parameters in one Undo step.",
            .inputSchema = makeObjectSchema(props, {"oscillator"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"instrument", "oscillator", "enabled", "params"}, error))
                    return invalidParams(error);
                const auto instNum = resolveInstrumentArg(ctx, args, false, error);
                if (!instNum)
                    return invalidParams(error);
                const auto oscNum = resolveOscillatorArg(args, true, error);
                if (!oscNum)
                    return invalidParams(error);
                const auto enabledArg = getStrictBool(args, "enabled", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (*oscNum == 1 && enabledArg && !*enabledArg)
                    return invalidParams("Oscillator 1 is always enabled and cannot be disabled.");

                std::vector<std::pair<std::string, ControlValue>> updates;
                bool setsWaveformToDrawn = false;
                if (args.contains("params")) {
                    const auto* paramsObj = args["params"].getDynamicObject();
                    if (paramsObj == nullptr)
                        return invalidParams("Argument 'params' must be an object.");
                    const auto& pProps = paramsObj->getProperties();
                    for (int i = 0; i < pProps.size(); ++i) {
                        const juce::String key = pProps.getName(i).toString();
                        const auto foundControl = findControl(key.toStdString());
                        if (!foundControl || !isEditableControl(controlInfo(*foundControl)))
                            return invalidParams("Unknown oscillator parameter '" + key + "'.");
                        const auto& info = controlInfo(*foundControl);
                        if (info.ofWholeSound)
                            return invalidParams("Parameter '" + key +
                                                 "' is an instrument-level setting; use set_instrument_params instead.");
                        const auto parsedVal = parseControlValue(info, pProps.getValueAt(i), error);
                        if (!parsedVal)
                            return invalidParams(error);
                        if (*foundControl == Control::waveform &&
                            *parsedVal == ControlValue{std::string(drawnWaveform)})
                            setsWaveformToDrawn = true;
                        updates.emplace_back(key.toStdString(), *parsedVal);
                    }
                }

                if (!enabledArg && updates.empty())
                    return invalidParams("Provide 'enabled' and/or a non-empty 'params' object.");

                const auto& inst = *ctx.editor.song().findInstrument(*instNum);
                const auto oscIndex = static_cast<std::size_t>(*oscNum - 1);
                ControlValues nextSettings = settingsOf(inst, oscIndex);

                if (*oscNum >= 2) {
                    const bool wasUninitialized = nextSettings.empty();
                    if (wasUninitialized) {
                        if (!enabledArg || !*enabledArg) {
                            if (!updates.empty())
                                return invalidParams("Oscillator " + juce::String(*oscNum) +
                                                     " has not been enabled yet. Pass enabled: true to enable it.");
                            // Disabling a never-enabled oscillator is an idempotent no-op.
                            auto payload = buildOscillatorPayload(inst, *oscNum, false);
                            payload->setProperty("instrument", instNum->value());
                            payload->setProperty("canUndo", ctx.editor.canUndo());
                            payload->setProperty("canRedo", ctx.editor.canRedo());
                            return toolOk(payload);
                        }
                        nextSettings = settingsOfOneOscillator(inst.controls, controlTable());
                    }
                    if (enabledArg)
                        nextSettings[std::string(oscillatorSwitch)] =
                            std::string(*enabledArg ? oscillatorIsOn : oscillatorIsOff);
                }

                if (setsWaveformToDrawn && drawnWaveIn(nextSettings) == nullptr)
                    return invalidParams(
                        "Cannot select waveform 'drawn' before a custom drawn waveform exists on this oscillator; call set_drawn_wave first.");

                for (const auto& [id, val] : updates)
                    nextSettings[id] = val;

                const Command cmd = setOscillator(*instNum, oscIndex, std::move(nextSettings));
                if (const Status allowed = ctx.editor.check(cmd); !allowed)
                    return toolError(juce::String::fromUTF8(allowed.error().message.c_str()));
                if (!ctx.workspace.change(cmd))
                    return toolError("Could not update oscillator parameters.");

                const auto& updated = *ctx.editor.song().findInstrument(*instNum);
                auto payload = buildOscillatorPayload(updated, *oscNum, false);
                payload->setProperty("instrument", instNum->value());
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("scope",
                           makeStringProperty("Filter by control scope (default 'all').",
                                              {"all", "oscillator", "instrument"}));

        registry.registerTool({
            .name = "list_synth_controls",
            .domain = "instruments",
            .description =
                "Lists all RibBit synth control IDs, groups, units, ranges, defaults, and allowed choices from ControlTable.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext&, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"scope"}, error))
                    return invalidParams(error);
                const auto scopeArg = getStrictString(args, "scope", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const juce::String scope = scopeArg.value_or("all");
                if (scope != "all" && scope != "oscillator" && scope != "instrument")
                    return invalidParams("Argument 'scope' must be 'all', 'oscillator', or 'instrument'.");

                juce::Array<juce::var> list;
                for (const auto& info : controlTable()) {
                    if (!isEditableControl(info))
                        continue;
                    if (scope == "oscillator" && info.ofWholeSound)
                        continue;
                    if (scope == "instrument" && !info.ofWholeSound)
                        continue;

                    auto item = makeObject();
                    item->setProperty("id", controlId(info));
                    item->setProperty("name", juce::String::fromUTF8(info.name.data(), static_cast<int>(info.name.size())));
                    item->setProperty("group",
                                      juce::String::fromUTF8(info.group.data(), static_cast<int>(info.group.size())));
                    item->setProperty("scope", info.ofWholeSound ? "instrument" : "oscillator");
                    item->setProperty("unit", juce::String::fromUTF8(info.unit.data(), static_cast<int>(info.unit.size())));
                    item->setProperty("scale", scaleName(info.scale));
                    item->setProperty("canBeOff", canBeOff(info));
                    item->setProperty("defaultValue", controlValueToJson(info, {}));
                    if (info.scale == ControlScale::choice) {
                        juce::Array<juce::var> choices;
                        for (const auto& c : info.choices)
                            choices.add(juce::String::fromUTF8(c.id.data(), static_cast<int>(c.id.size())));
                        item->setProperty("choices", choices);
                    } else {
                        item->setProperty("lowest", lowestNumber(info));
                        item->setProperty("highest", highestNumber(info));
                    }
                    list.add(toVar(item));
                }

                auto payload = makeObject();
                payload->setProperty("scope", scope);
                payload->setProperty("controls", list);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("instrument",
                           makeIntegerProperty("Optional 1-based instrument number (defaults to selected instrument).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));
        props->setProperty("oscillator",
                           makeIntegerProperty("Optional 1-based oscillator number (1-4, defaults to 1).", 1,
                                               static_cast<int>(mostOscillators)));

        registry.registerTool({
            .name = "get_drawn_wave",
            .domain = "instruments",
            .description = "Reads the custom drawn waveform points and metadata for an instrument oscillator.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"instrument", "oscillator"}, error))
                    return invalidParams(error);
                const auto instNum = resolveInstrumentArg(ctx, args, false, error);
                if (!instNum)
                    return invalidParams(error);
                const auto oscNum = resolveOscillatorArg(args, false, error);
                if (!oscNum)
                    return invalidParams(error);

                const auto& inst = *ctx.editor.song().findInstrument(*instNum);
                const auto& settings = settingsOf(inst, static_cast<std::size_t>(*oscNum - 1));
                const DrawnWave* drawn = drawnWaveIn(settings);
                const bool isActive =
                    drawn != nullptr && controlValueToJson(controlInfo(Control::waveform), settings) == "drawn";

                juce::Array<juce::var> pts;
                if (drawn != nullptr) {
                    for (const std::int16_t p : drawn->points)
                        pts.add(static_cast<int>(p));
                }

                auto payload = makeObject();
                payload->setProperty("instrument", instNum->value());
                payload->setProperty("oscillator", *oscNum);
                payload->setProperty("hasDrawnWave", drawn != nullptr);
                payload->setProperty("isActive", isActive);
                payload->setProperty("name", drawn != nullptr ? juce::String::fromUTF8(drawn->name.c_str()) : juce::String{});
                payload->setProperty("pointCount", drawn != nullptr ? static_cast<int>(drawn->points.size()) : 0);
                payload->setProperty("points", pts);
                return toolOk(payload);
            },
        });
    }

    {
        auto itemSchema = makeObject();
        itemSchema->setProperty("type", "integer");
        itemSchema->setProperty("minimum", -DrawnWave::highest);
        itemSchema->setProperty("maximum", DrawnWave::highest);

        auto pointsSchema = makeObject();
        pointsSchema->setProperty("type", "array");
        pointsSchema->setProperty("description",
                                  "Waveform cycle points: 2 to 1024 integers each in [-10000, 10000].");
        pointsSchema->setProperty("minItems", static_cast<int>(DrawnWave::fewestPoints));
        pointsSchema->setProperty("maxItems", static_cast<int>(DrawnWave::mostPoints));
        pointsSchema->setProperty("items", toVar(itemSchema));

        auto props = makeObject();
        props->setProperty("instrument",
                           makeIntegerProperty("Optional 1-based instrument number (defaults to selected instrument).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));
        props->setProperty("oscillator",
                           makeIntegerProperty("Optional 1-based oscillator number (1-4, defaults to 1).", 1,
                                               static_cast<int>(mostOscillators)));
        props->setProperty("points", toVar(pointsSchema));
        props->setProperty("name", makeStringProperty("Optional drawn waveform name (0-40 characters)."));
        props->setProperty("select",
                           makeBooleanProperty("Switch the oscillator waveform to 'drawn' immediately (default true)."));
        props->setProperty("enableOscillator",
                           makeBooleanProperty("Enable oscillator 2-4 if it has not been enabled yet (default false)."));

        registry.registerTool({
            .name = "set_drawn_wave",
            .domain = "instruments",
            .description =
                "Writes a custom drawn waveform (2-1024 integers in -10000..10000) to an oscillator through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"points"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"instrument", "oscillator", "points", "name", "select", "enableOscillator"},
                                       error))
                    return invalidParams(error);
                const auto instNum = resolveInstrumentArg(ctx, args, false, error);
                if (!instNum)
                    return invalidParams(error);
                const auto oscNum = resolveOscillatorArg(args, false, error);
                if (!oscNum)
                    return invalidParams(error);
                const auto rawName = getStrictString(args, "name", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto selectWave = getStrictBool(args, "select", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto enableOsc = getStrictBool(args, "enableOscillator", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (!args.contains("points") || !args["points"].isArray())
                    return invalidParams("Argument 'points' must be an array of integers.");
                const auto* arr = args["points"].getArray();
                const auto pointCount = static_cast<std::size_t>(arr->size());
                if (pointCount < DrawnWave::fewestPoints || pointCount > DrawnWave::mostPoints)
                    return invalidParams("Argument 'points' must contain between " +
                                         juce::String(static_cast<int>(DrawnWave::fewestPoints)) + " and " +
                                         juce::String(static_cast<int>(DrawnWave::mostPoints)) + " points.");

                DrawnWave wave;
                if (rawName) {
                    const std::string utf8 = rawName->trim().toStdString();
                    if (characterCount(utf8) > DrawnWave::longestName)
                        return invalidParams("Drawn wave name must be at most " + juce::String(DrawnWave::longestName) +
                                             " characters.");
                    wave.name = utf8;
                }
                wave.points.reserve(pointCount);
                for (int i = 0; i < arr->size(); ++i) {
                    const juce::var& elem = arr->getReference(i);
                    if (elem.isBool() || (!elem.isInt() && !elem.isInt64()))
                        return invalidParams("Drawn wave point at index " + juce::String(i) + " must be an integer.");
                    const auto v = static_cast<juce::int64>(elem);
                    if (v < -DrawnWave::highest || v > DrawnWave::highest)
                        return invalidParams("Drawn wave point at index " + juce::String(i) + " must be between " +
                                             juce::String(-DrawnWave::highest) + " and " +
                                             juce::String(DrawnWave::highest) + ".");
                    wave.points.push_back(static_cast<std::int16_t>(v));
                }

                const auto& inst = *ctx.editor.song().findInstrument(*instNum);
                const auto oscIndex = static_cast<std::size_t>(*oscNum - 1);
                ControlValues nextSettings = settingsOf(inst, oscIndex);
                if (*oscNum >= 2 && nextSettings.empty()) {
                    if (!enableOsc.value_or(false))
                        return invalidParams("Oscillator " + juce::String(*oscNum) +
                                             " has not been enabled yet. Pass enableOscillator: true to enable it.");
                    nextSettings = settingsOfOneOscillator(inst.controls, controlTable());
                    nextSettings[std::string(oscillatorSwitch)] = std::string(oscillatorIsOn);
                }

                nextSettings[std::string(drawnWaveSetting)] = wave;
                if (selectWave.value_or(true))
                    nextSettings[std::string(controlInfo(Control::waveform).id)] = std::string(drawnWaveform);

                const Command cmd = setOscillator(*instNum, oscIndex, std::move(nextSettings));
                if (const Status allowed = ctx.editor.check(cmd); !allowed)
                    return toolError(juce::String::fromUTF8(allowed.error().message.c_str()));
                if (!ctx.workspace.change(cmd))
                    return toolError("Could not set drawn waveform.");

                const auto& updated = *ctx.editor.song().findInstrument(*instNum);
                const auto& updatedSettings = settingsOf(updated, oscIndex);
                const bool isActive =
                    controlValueToJson(controlInfo(Control::waveform), updatedSettings) == "drawn";

                auto payload = makeObject();
                payload->setProperty("instrument", instNum->value());
                payload->setProperty("oscillator", *oscNum);
                payload->setProperty("hasDrawnWave", true);
                payload->setProperty("isActive", isActive);
                payload->setProperty("name", juce::String::fromUTF8(wave.name.c_str()));
                payload->setProperty("pointCount", static_cast<int>(wave.points.size()));
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("source",
                           makeStringProperty("Optional preset source filter (default 'all').",
                                              {"all", "factory", "user", "defaults", "song"}));
        props->setProperty("folder",
                           makeStringProperty("Optional folder name filter (case-insensitive, e.g. 'Kick', 'Bass', 'Custom 1')."));
        props->setProperty("query", makeStringProperty("Optional case-insensitive substring filter on name or purpose."));

        registry.registerTool({
            .name = "list_presets",
            .domain = "instruments",
            .description =
                "Lists RibBit's 304 factory presets across 7 folders (Kick, Snare, Hat, Crash, Bass, Lead, Pad), user presets, built-in defaults, and song-saved sounds.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"source", "folder", "query"}, error))
                    return invalidParams(error);
                const auto sourceArg = getStrictString(args, "source", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto folderArg = getStrictString(args, "folder", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto queryArg = getStrictString(args, "query", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const juce::String source = sourceArg.value_or("all");
                if (source != "all" && source != "factory" && source != "user" && source != "defaults" &&
                    source != "song")
                    return invalidParams("Argument 'source' must be 'all', 'factory', 'user', 'defaults', or 'song'.");

                const juce::String folderFilter = folderArg ? folderArg->trim() : juce::String{};
                const juce::String query = queryArg ? queryArg->trim() : juce::String{};

                if (source == "factory" && folderFilter.isNotEmpty() && !isKnownFactoryFolder(folderFilter.toStdString()))
                    return invalidParams("Unknown factory folder '" + folderFilter +
                                         "'. Expected one of: " + factoryFolderNamesList() + ".");

                juce::Array<juce::var> foldersOut;
                juce::Array<juce::var> presetsOut;
                int factoryTotal = 0;

                const auto addPresetItem = [&](const juce::String& src, const juce::String& fld, const Instrument& sound,
                                               std::string_view purpose) {
                    const juce::String name = juce::String::fromUTF8(sound.name.c_str());
                    const juce::String purposeStr =
                        juce::String::fromUTF8(purpose.data(), static_cast<int>(purpose.size()));
                    if (!matchesQuery(name, purposeStr, query))
                        return false;
                    auto item = makeObject();
                    item->setProperty("source", src);
                    item->setProperty("folder", fld);
                    item->setProperty("name", name);
                    item->setProperty("purpose", purposeStr);
                    item->setProperty("isDrum", sound.isDrum);
                    presetsOut.add(toVar(item));
                    return true;
                };

                if (source == "all" || source == "factory") {
                    for (const auto& folder : factoryFolders()) {
                        factoryTotal += static_cast<int>(folder.presets.size());
                        if (folderFilter.isNotEmpty() && !isSameName(folder.name, folderFilter.toStdString()))
                            continue;
                        int matchedInFolder = 0;
                        for (const auto& preset : folder.presets) {
                            if (addPresetItem("factory", folder.name, preset.sound, preset.purpose))
                                ++matchedInFolder;
                        }
                        auto fObj = makeObject();
                        fObj->setProperty("source", "factory");
                        fObj->setProperty("name", folder.name);
                        fObj->setProperty("count", matchedInFolder);
                        foldersOut.add(toVar(fObj));
                    }
                }

                if (source == "all" || source == "user") {
                    const std::string targetDiskFolder =
                        folderFilter.isNotEmpty() ? folderNamed(folderFilter.toStdString(), wordsForSounds) : "";
                    for (const auto& diskFolder : ctx.ownPresets.folders()) {
                        if (isFolderOfWaves(diskFolder))
                            continue;
                        const juce::String shown = shownFolderName(diskFolder, wordsForSounds);
                        if (folderFilter.isNotEmpty() && !isSameName(diskFolder, targetDiskFolder) &&
                            !isSameName(shown.toStdString(), folderFilter.toStdString()))
                            continue;
                        int matchedInFolder = 0;
                        for (const auto& own : ctx.ownPresets.all()) {
                            if (ownWaveIn(own) != nullptr || !isSameName(own.folder, diskFolder))
                                continue;
                            if (addPresetItem("user", shown, own.sound, "Your own sound"))
                                ++matchedInFolder;
                        }
                        auto fObj = makeObject();
                        fObj->setProperty("source", "user");
                        fObj->setProperty("name", shown);
                        fObj->setProperty("count", matchedInFolder);
                        foldersOut.add(toVar(fObj));
                    }
                }

                if (source == "all" || source == "defaults") {
                    if (folderFilter.isEmpty() || isSameName("Defaults", folderFilter.toStdString())) {
                        int matched = 0;
                        for (const auto& preset : builtInPresets()) {
                            if (addPresetItem("defaults", "Defaults", preset.sound, preset.purpose))
                                ++matched;
                        }
                        auto fObj = makeObject();
                        fObj->setProperty("source", "defaults");
                        fObj->setProperty("name", "Defaults");
                        fObj->setProperty("count", matched);
                        foldersOut.add(toVar(fObj));
                    }
                }

                if (source == "all" || source == "song") {
                    if (folderFilter.isEmpty() || isSameName(thisSong, folderFilter.toStdString())) {
                        int matched = 0;
                        for (const auto& saved : ctx.editor.song().savedSounds) {
                            if (addPresetItem("song", thisSong, saved, "Saved in this song"))
                                ++matched;
                        }
                        auto fObj = makeObject();
                        fObj->setProperty("source", "song");
                        fObj->setProperty("name", thisSong);
                        fObj->setProperty("count", matched);
                        foldersOut.add(toVar(fObj));
                    }
                }

                auto payload = makeObject();
                payload->setProperty("source", source);
                if (folderFilter.isNotEmpty())
                    payload->setProperty("folder", folderFilter);
                if (query.isNotEmpty())
                    payload->setProperty("query", query);
                payload->setProperty("folders", foldersOut);
                payload->setProperty("presets", presetsOut);
                payload->setProperty("totalCount", presetsOut.size());
                if (source == "all" || source == "factory")
                    payload->setProperty("factoryTotal", factoryTotal);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("name", makeStringProperty("Exact preset name to load (case-insensitive)."));
        props->setProperty("source",
                           makeStringProperty("Optional source ('factory', 'user', 'defaults', or 'song').",
                                              {"factory", "user", "defaults", "song"}));
        props->setProperty("folder",
                           makeStringProperty("Optional folder name (e.g. 'Kick', 'Bass', 'Custom 1', or user subfolder)."));
        props->setProperty("instrument",
                           makeIntegerProperty("Optional 1-based target instrument slot (defaults to selected instrument).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));
        props->setProperty("create",
                           makeBooleanProperty("Create a new instrument slot with this preset instead of replacing one (default false)."));

        registry.registerTool({
            .name = "load_preset",
            .domain = "instruments",
            .description =
                "Loads a factory, user, built-in default, or song-saved preset into an instrument slot through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"name"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"name", "source", "folder", "instrument", "create"}, error))
                    return invalidParams(error);
                const auto rawName = getStrictString(args, "name", true, error);
                if (!rawName)
                    return invalidParams(error);
                if (rawName->trim().isEmpty())
                    return invalidParams("Argument 'name' must not be empty.");
                const auto sourceArg = getStrictString(args, "source", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto folderArg = getStrictString(args, "folder", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto createArg = getStrictBool(args, "create", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const bool createNew = createArg.value_or(false);
                if (createNew && args.contains("instrument"))
                    return invalidParams("Cannot specify both 'instrument' and 'create: true'.");

                std::optional<InstrumentNumber> targetSlot;
                if (!createNew) {
                    targetSlot = resolveInstrumentArg(ctx, args, false, error);
                    if (!targetSlot)
                        return invalidParams(error);
                }

                if (sourceArg && *sourceArg != "factory" && *sourceArg != "user" && *sourceArg != "defaults" &&
                    *sourceArg != "song")
                    return invalidParams("Argument 'source' must be 'factory', 'user', 'defaults', or 'song'.");

                const juce::String folderFilter = folderArg ? folderArg->trim() : juce::String{};
                if (folderArg && (hasControlChars(*folderArg) || folderArg->containsChar('/') ||
                                  folderArg->containsChar('\\') || folderArg->contains("..")))
                    return invalidParams("Argument 'folder' must not contain path separators, traversal sequences, or control characters.");
                if (sourceArg && *sourceArg == "factory" && folderFilter.isNotEmpty() &&
                    !isKnownFactoryFolder(folderFilter.toStdString()))
                    return invalidParams("Unknown factory folder '" + folderFilter +
                                         "'. Expected one of: " + factoryFolderNamesList() + ".");

                if (sourceArg && *sourceArg == "user" && folderFilter.isNotEmpty()) {
                    std::string checkedFolder;
                    if (!validateSafeUserFolder(folderFilter, checkedFolder, error))
                        return invalidParams(error);
                }

                const std::string wantedName = rawName->trim().toStdString();
                std::vector<ResolvedPreset> matches;

                const auto includeSource = [&](const char* src) { return !sourceArg || *sourceArg == src; };

                if (includeSource("factory")) {
                    for (const auto& folder : factoryFolders()) {
                        if (folderFilter.isNotEmpty() && !isSameName(folder.name, folderFilter.toStdString()))
                            continue;
                        for (const auto& preset : folder.presets) {
                            if (isSameName(preset.sound.name, wantedName))
                                matches.push_back({"factory", folder.name, &preset.sound});
                        }
                    }
                }

                if (includeSource("user")) {
                    const std::string targetDiskFolder =
                        folderFilter.isNotEmpty() ? folderNamed(folderFilter.toStdString(), wordsForSounds) : "";
                    for (const auto& own : ctx.ownPresets.all()) {
                        if (ownWaveIn(own) != nullptr)
                            continue;
                        const juce::String shown = shownFolderName(own.folder, wordsForSounds);
                        if (folderFilter.isNotEmpty() && !isSameName(own.folder, targetDiskFolder) &&
                            !isSameName(shown.toStdString(), folderFilter.toStdString()))
                            continue;
                        if (isSameName(own.sound.name, wantedName))
                            matches.push_back({"user", shown, &own.sound});
                    }
                }

                if (includeSource("defaults")) {
                    if (folderFilter.isEmpty() || isSameName("Defaults", folderFilter.toStdString())) {
                        for (const auto& preset : builtInPresets()) {
                            if (isSameName(preset.sound.name, wantedName))
                                matches.push_back({"defaults", "Defaults", &preset.sound});
                        }
                    }
                }

                if (includeSource("song")) {
                    if (folderFilter.isEmpty() || isSameName(thisSong, folderFilter.toStdString())) {
                        for (const auto& saved : ctx.editor.song().savedSounds) {
                            if (isSameName(saved.name, wantedName))
                                matches.push_back({"song", thisSong, &saved});
                        }
                    }
                }

                if (matches.empty())
                    return toolError("Preset '" + rawName->trim() + "' was not found.");
                if (matches.size() > 1)
                    return invalidParams("Preset name '" + rawName->trim() +
                                         "' matches multiple presets; specify 'source' and/or 'folder'.");

                const auto& picked = matches.front();
                const Instrument presetCopy = *picked.sound;

                if (createNew) {
                    if (ctx.editor.song().trackLock)
                        return toolError("Turn off Track Lock to create a new instrument from a preset.");
                    if (static_cast<int>(ctx.editor.song().instruments.size()) >= InstrumentNumber::highest)
                        return toolError("Song already has the maximum of " + juce::String(InstrumentNumber::highest) +
                                         " instruments.");
                }

                Command cmd = createNew ? addInstrument(presetCopy) : replaceInstrument(*targetSlot, presetCopy);
                const auto rules = soundRulesOf(controlTable());
                cmd.change = [inner = std::move(cmd.change), rules](Song& song) -> Status {
                    const Status changed = inner(song);
                    return changed ? checkSongFits(song, rules) : changed;
                };

                if (const Status allowed = ctx.editor.check(cmd); !allowed)
                    return toolError(juce::String::fromUTF8(allowed.error().message.c_str()));
                if (!ctx.workspace.change(cmd))
                    return toolError("Could not load preset.");

                const InstrumentNumber loadedSlot =
                    createNew ? InstrumentNumber{static_cast<int>(ctx.editor.song().instruments.size())} : *targetSlot;
                if (createNew)
                    ctx.workspace.setInstrument(loadedSlot);

                const auto& loaded = *ctx.editor.song().findInstrument(loadedSlot);
                auto payload = makeObject();
                payload->setProperty("instrument", loadedSlot.value());
                payload->setProperty("name", juce::String::fromUTF8(loaded.name.c_str()));
                payload->setProperty("source", picked.source);
                payload->setProperty("folder", picked.folder);
                payload->setProperty("isDrum", loaded.isDrum);
                payload->setProperty("instrumentCount", static_cast<int>(ctx.editor.song().instruments.size()));
                payload->setProperty("selectedInstrument", ctx.workspace.instrument().value());
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("name",
                           makeStringProperty("Safe user preset name (1-40 chars, no path separators or reserved names)."));
        props->setProperty("instrument",
                           makeIntegerProperty("Optional 1-based source instrument number (defaults to selected instrument).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));
        props->setProperty("folder",
                           makeStringProperty("Optional user folder name (defaults to 'Custom 1'; single safe subfolder name)."));
        props->setProperty("overwrite",
                           makeBooleanProperty("Replace an existing user preset with the same name in that folder (default false)."));

        registry.registerTool({
            .name = "save_user_preset",
            .domain = "instruments",
            .description =
                "Saves an instrument to RibBit's user presets library with strict filename and folder-name safety validation.",
            .inputSchema = makeObjectSchema(props, {"name"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                if (!rejectUnknownArgs(args, {"name", "instrument", "folder", "overwrite"}, error))
                    return invalidParams(error);
                const auto instNum = resolveInstrumentArg(ctx, args, false, error);
                if (!instNum)
                    return invalidParams(error);
                const auto rawName = getStrictString(args, "name", true, error);
                if (!rawName)
                    return invalidParams(error);
                const auto rawFolder = getStrictString(args, "folder", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto overwriteArg = getStrictBool(args, "overwrite", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                std::string safeName;
                if (!validateSafePresetOrFolderName(*rawName, "Preset name", safeName, error))
                    return invalidParams(error);

                std::string diskFolder;
                if (rawFolder && !validateSafeUserFolder(*rawFolder, diskFolder, error))
                    return invalidParams(error);

                const auto& sourceInst = *ctx.editor.song().findInstrument(*instNum);
                Instrument savedSound = sourceInst;
                savedSound.colour.reset();
                savedSound.name = safeName;

                const OwnPresetId id{safeName, diskFolder};
                OwnPreset ownPreset{savedSound, diskFolder, reportOnceSaved(savedSound, soundRulesOf(controlTable()))};
                if (ownWaveIn(ownPreset) != nullptr)
                    return invalidParams("Cannot save a user preset in the Waves folder.");

                // Check for existing preset with the same name in the target folder.
                OwnPresetNumber existingNumber = 0;
                for (const auto& existing : ctx.ownPresets.all()) {
                    if (isSamePreset(existing.id(), id)) {
                        existingNumber = existing.number;
                        break;
                    }
                }

                const bool overwrite = overwriteArg.value_or(false);
                if (existingNumber != 0 && !overwrite)
                    return toolError("A user preset named '" + juce::String::fromUTF8(safeName.c_str()) +
                                     "' already exists in " + shownFolderName(diskFolder, wordsForSounds) +
                                     ". Pass overwrite: true to replace it.");

                if (!diskFolder.empty()) {
                    const auto existingFolders = ctx.ownPresets.folders();
                    const bool folderExists = std::ranges::any_of(
                        existingFolders, [&](const std::string& f) { return isSameName(f, diskFolder); });
                    if (!folderExists) {
                        if (const Status made = ctx.ownPresets.makeFolder(diskFolder); !made)
                            return toolError(juce::String::fromUTF8(made.error().message.c_str()));
                    }
                }

                bool wasOverwritten = false;
                if (existingNumber != 0) {
                    if (const Status replaced = ctx.ownPresets.replace(existingNumber, std::move(ownPreset)); !replaced)
                        return toolError(juce::String::fromUTF8(replaced.error().message.c_str()));
                    wasOverwritten = true;
                } else {
                    if (const Status canTake = ctx.ownPresets.mayTake(id, 0); !canTake)
                        return toolError(juce::String::fromUTF8(canTake.error().message.c_str()));
                    if (const Status saved = ctx.ownPresets.save(std::move(ownPreset)); !saved)
                        return toolError(juce::String::fromUTF8(saved.error().message.c_str()));
                }

                ctx.ownPresets.changes.sendChangeMessage();

                auto payload = makeObject();
                payload->setProperty("saved", true);
                payload->setProperty("instrument", instNum->value());
                payload->setProperty("name", juce::String::fromUTF8(safeName.c_str()));
                payload->setProperty("folder", shownFolderName(diskFolder, wordsForSounds));
                payload->setProperty("overwritten", wasOverwritten);
                payload->setProperty("persistedToDisk", ctx.ownPresets.areKeptForNextTime());
                return toolOk(payload);
            },
        });
    }
}

} // namespace iconsequence::mcp
