#include "songfile/format/FieldReader.h"

#include "core/support/Text.h"
#include "songfile/format/CleanText.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace iconsequence {

FieldReader::FieldReader(JsonValue object, std::initializer_list<std::string_view> known) : isObject(object.isObject())
{
    if (known.size() > mostFields)
        throw std::length_error("raise FieldReader::mostFields");
    for (const std::string_view name : known)
        fields[fieldCount++].name = name;
    if (!isObject) {
        repairedNames.push_back("all of it");
        return;
    }
    for (const JsonMember& member : object.members()) {
        Field* field = find(member.name);
        if (!field)
            unknownNames.push_back(member.name);
        else if (field->value.exists())
            repairedNames.push_back(field->name);
        else
            field->value = member.value;
    }
}

JsonValue FieldReader::any(std::string_view name)
{
    const JsonValue value = find(name)->value;
    if (!value.exists() && isObject)
        missingNames.push_back(name);
    return value;
}

JsonValue FieldReader::list(std::string_view name)
{
    const JsonValue value = any(name);
    if (!value.exists() || value.isList())
        return value;
    markRepaired(name);
    return {};
}

JsonValue FieldReader::object(std::string_view name)
{
    const JsonValue value = any(name);
    if (!value.exists() || value.isObject())
        return value;
    markRepaired(name);
    return {};
}

std::string FieldReader::text(std::string_view name, int mostCharacters, std::string_view fallback)
{
    const JsonValue value = any(name);
    const auto text = value.text();
    if (value.exists() && (!text || characterCount(*text) > mostCharacters))
        markRepaired(name);
    return std::string(text ? firstCharacters(*text, mostCharacters) : fallback);
}

bool FieldReader::flag(std::string_view name, bool fallback)
{
    return readFlag(name, any(name), fallback);
}

bool FieldReader::optionalFlag(std::string_view name)
{
    return readFlag(name, find(name)->value, false);
}

bool FieldReader::readFlag(std::string_view name, JsonValue value, bool fallback)
{
    const auto flag = value.flag();
    if (value.exists() && !flag)
        markRepaired(name);
    return flag.value_or(fallback);
}

std::optional<int> FieldReader::nearest(std::string_view name, int lowest, int highest)
{
    const auto number = rounded(name);
    if (!number)
        return std::nullopt;
    const double allowed = std::clamp(*number, static_cast<double>(lowest), static_cast<double>(highest));
    if (allowed != *number)
        markRepaired(name);
    return static_cast<int>(allowed);
}

std::optional<int> FieldReader::exact(std::string_view name, int lowest, int highest)
{
    const auto number = rounded(name);
    if (!number || *number < lowest || *number > highest)
        return std::nullopt;
    return static_cast<int>(*number);
}

FieldReader::Field* FieldReader::find(std::string_view name)
{
    const auto end = fields.begin() + static_cast<std::ptrdiff_t>(fieldCount);
    const auto found = std::find_if(fields.begin(), end, [&](const Field& field) { return field.name == name; });
    return found == end ? nullptr : &*found;
}

std::optional<double> FieldReader::rounded(std::string_view name)
{
    const JsonValue value = any(name);
    const auto number = value.number();
    if (value.exists() && (!number || *number != std::round(*number)))
        markRepaired(name);
    return number ? std::optional(std::round(*number)) : std::nullopt;
}

} // namespace iconsequence
