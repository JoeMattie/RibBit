#include "songfile/format/JsonTree.h"

#include "songfile/format/FileLimits.h"
#include "songfile/format/JsonWriter.h"

#include <yyjson.h>

#include <algorithm>
#include <limits>

namespace iconsequence {

namespace {

// The library takes 16 bytes for each value and each name. A 64 MB file that follows our writing rules has
// fewer than this, so only a file made to use up memory can have more.
constexpr std::size_t mostValues = 16'000'000;

constexpr std::string_view byteOrderMark = "\xef\xbb\xbf";

struct Shape {
    std::size_t values = 1;
    int levels = 0;
};

/// Counts without taking the text apart. For a text that is not JSON the counts mean nothing, but are safe.
Shape shapeOf(std::string_view text)
{
    Shape shape;
    int level = 0;
    bool insideText = false;
    for (std::size_t index = 0; index < text.size(); ++index) {
        const char byte = text[index];
        if (insideText) {
            if (byte == '\\')
                ++index;
            else if (byte == '"')
                insideText = false;
        } else if (byte == '"') {
            insideText = true;
        } else if (byte == '[' || byte == '{') {
            ++shape.values;
            shape.levels = std::max(shape.levels, ++level);
        } else if (byte == ']' || byte == '}') {
            --level;
        } else if (byte == ',' || byte == ':') {
            ++shape.values;
        }
    }
    return shape;
}

void appendCompact(JsonValue value, std::string& text);

void appendMembers(JsonValue value, bool named, std::string& text)
{
    text += named ? '{' : '[';
    bool first = true;
    for (const JsonMember& member : value.members()) {
        if (!first)
            text += ',';
        first = false;
        if (named) {
            appendQuoted(text, member.name);
            text += ':';
        }
        appendCompact(member.value, text);
    }
    text += named ? '}' : ']';
}

// Calls itself once for each level, and a JsonTree has 32 at most.
void appendCompact(JsonValue value, std::string& text)
{
    if (value.isObject() || value.isList())
        appendMembers(value, value.isObject(), text);
    else
        text += value.compactText();
}

} // namespace

bool JsonValue::isObject() const
{
    return yyjson_is_obj(value);
}

bool JsonValue::isList() const
{
    return yyjson_is_arr(value);
}

std::optional<double> JsonValue::number() const
{
    const char* digits = yyjson_get_raw(value);
    if (!digits)
        return std::nullopt;
    yyjson_val read{};
    if (yyjson_read_number(digits, &read, 0, nullptr, nullptr))
        return yyjson_get_num(&read);
    constexpr double largest = std::numeric_limits<double>::max();
    return digits[0] == '-' ? -largest : largest;
}

std::optional<std::string_view> JsonValue::text() const
{
    if (!yyjson_is_str(value))
        return std::nullopt;
    return std::string_view(yyjson_get_str(value), yyjson_get_len(value));
}

std::optional<bool> JsonValue::flag() const
{
    if (!yyjson_is_bool(value))
        return std::nullopt;
    return yyjson_get_bool(value);
}

JsonMembers JsonValue::members() const
{
    if (!isObject() && !isList())
        return {{}, 0};
    const std::size_t count = yyjson_get_len(value);
    return {JsonMembers::Iterator(count == 0 ? nullptr : value + 1, count, isObject()), count};
}

std::string JsonValue::compactText() const
{
    std::string result;
    if (isObject() || isList())
        appendCompact(*this, result);
    else if (yyjson_is_raw(value))
        result.assign(yyjson_get_raw(value), yyjson_get_len(value));
    else if (const auto string = text())
        appendQuoted(result, *string);
    else if (const auto yes = flag())
        result = *yes ? "true" : "false";
    else
        result = "null";
    return result;
}

JsonMember JsonMembers::Iterator::operator*() const
{
    if (!hasNames)
        return {{}, JsonValue(next)};
    return {{yyjson_get_str(next), yyjson_get_len(next)}, JsonValue(next + 1)};
}

JsonMembers::Iterator& JsonMembers::Iterator::operator++()
{
    // After the last one there may be no memory left to point at.
    if (--left > 0)
        next = unsafe_yyjson_get_next(hasNames ? next + 1 : next);
    return *this;
}

std::optional<JsonTree> JsonTree::read(std::string_view text, JsonProblem& problem)
{
    if (text.starts_with(byteOrderMark))
        text.remove_prefix(byteOrderMark.size());
    problem = JsonProblem::tooBig;
    if (text.size() > largestFile)
        return std::nullopt;
    const Shape shape = shapeOf(text);
    if (shape.values > mostValues)
        return std::nullopt;
    // Without the flag for reading in place, the library copies the text and leaves ours alone.
    JsonTree tree(yyjson_read(text.data(), text.size(), YYJSON_READ_NUMBER_AS_RAW));
    if (!tree.document) {
        problem = JsonProblem::notJson;
        return std::nullopt;
    }
    if (shape.levels > deepestLevel)
        return std::nullopt;
    return tree;
}

JsonValue JsonTree::root() const
{
    return JsonValue(yyjson_doc_get_root(document.get()));
}

void JsonTree::Release::operator()(yyjson_doc* source) const
{
    yyjson_doc_free(source);
}

} // namespace iconsequence
