#include "McpTypes.h"

#include <limits>

namespace iconsequence::mcp {

juce::DynamicObject::Ptr makeObject()
{
    return new juce::DynamicObject();
}

juce::var toVar(const juce::DynamicObject::Ptr& object)
{
    return juce::var{object.get()};
}

juce::var makeObjectSchema(const juce::DynamicObject::Ptr& properties, const juce::StringArray& required)
{
    auto schema = makeObject();
    schema->setProperty("type", "object");
    schema->setProperty("properties", toVar(properties != nullptr ? properties : makeObject()));
    if (!required.isEmpty()) {
        juce::Array<juce::var> requiredArray;
        for (const auto& name : required)
            requiredArray.add(name);
        schema->setProperty("required", requiredArray);
    }
    schema->setProperty("additionalProperties", false);
    return toVar(schema);
}

juce::var makeStringProperty(const juce::String& description, const juce::StringArray& enumValues)
{
    auto prop = makeObject();
    prop->setProperty("type", "string");
    prop->setProperty("description", description);
    if (!enumValues.isEmpty()) {
        juce::Array<juce::var> allowed;
        for (const auto& value : enumValues)
            allowed.add(value);
        prop->setProperty("enum", allowed);
    }
    return toVar(prop);
}

juce::var makeIntegerProperty(const juce::String& description, std::optional<int> minimum, std::optional<int> maximum)
{
    auto prop = makeObject();
    prop->setProperty("type", "integer");
    prop->setProperty("description", description);
    if (minimum)
        prop->setProperty("minimum", *minimum);
    if (maximum)
        prop->setProperty("maximum", *maximum);
    return toVar(prop);
}

juce::var makeBooleanProperty(const juce::String& description)
{
    auto prop = makeObject();
    prop->setProperty("type", "boolean");
    prop->setProperty("description", description);
    return toVar(prop);
}

ToolCallResult invalidParams(const juce::String& message)
{
    return JsonRpcError{.code = invalidParamsCode, .message = message, .data = {}};
}

ToolCallResult toolError(const juce::String& message, const juce::DynamicObject::Ptr& details)
{
    auto payload = details != nullptr ? details : makeObject();
    payload->setProperty("error", message);
    return ToolOutput{.structured = toVar(payload), .text = message, .isError = true};
}

ToolCallResult toolOk(const juce::DynamicObject::Ptr& payload)
{
    return ToolOutput{.structured = toVar(payload != nullptr ? payload : makeObject()), .text = {}, .isError = false};
}

std::optional<int> getStrictInt(const juce::NamedValueSet& args, const juce::Identifier& key, bool required,
                                juce::String& error)
{
    if (!args.contains(key)) {
        if (required)
            error = "Missing required integer argument '" + key.toString() + "'.";
        return std::nullopt;
    }
    const auto& value = args[key];
    if (!value.isInt() && !value.isInt64()) {
        error = "Argument '" + key.toString() + "' must be an integer.";
        return std::nullopt;
    }
    const auto wide = static_cast<juce::int64>(value);
    if (wide < std::numeric_limits<int>::min() || wide > std::numeric_limits<int>::max()) {
        error = "Argument '" + key.toString() + "' is out of 32-bit integer range.";
        return std::nullopt;
    }
    return static_cast<int>(wide);
}

std::optional<bool> getStrictBool(const juce::NamedValueSet& args, const juce::Identifier& key, bool required,
                                  juce::String& error)
{
    if (!args.contains(key)) {
        if (required)
            error = "Missing required boolean argument '" + key.toString() + "'.";
        return std::nullopt;
    }
    const auto& value = args[key];
    if (!value.isBool()) {
        error = "Argument '" + key.toString() + "' must be a boolean.";
        return std::nullopt;
    }
    return static_cast<bool>(value);
}

std::optional<juce::String> getStrictString(const juce::NamedValueSet& args, const juce::Identifier& key, bool required,
                                            juce::String& error)
{
    if (!args.contains(key)) {
        if (required)
            error = "Missing required string argument '" + key.toString() + "'.";
        return std::nullopt;
    }
    const auto& value = args[key];
    if (!value.isString()) {
        error = "Argument '" + key.toString() + "' must be a string.";
        return std::nullopt;
    }
    return value.toString();
}

} // namespace iconsequence::mcp
