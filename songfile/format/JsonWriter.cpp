#include "songfile/format/JsonWriter.h"

#include <yyjson.h>

#include <algorithm>
#include <array>
#include <utility>

namespace iconsequence {

namespace {

void appendEscaped(std::string& json, char byte)
{
    switch (byte) {
    case '"': json += "\\\""; return;
    case '\\': json += "\\\\"; return;
    case '\b': json += "\\b"; return;
    case '\f': json += "\\f"; return;
    case '\n': json += "\\n"; return;
    case '\r': json += "\\r"; return;
    case '\t': json += "\\t"; return;
    default: break;
    }
    if (static_cast<unsigned char>(byte) >= 0x20) {
        json += byte;
        return;
    }
    constexpr std::string_view digits = "0123456789abcdef";
    json += "\\u00";
    json += digits[static_cast<unsigned char>(byte) >> 4];
    json += digits[static_cast<unsigned char>(byte) & 0x0f];
}

/// Where the quoted text that starts here ends, just after its closing quote.
std::size_t endOfQuoted(std::string_view json, std::size_t start)
{
    std::size_t index = start + 1;
    while (index < json.size() && json[index] != '"')
        index += json[index] == '\\' ? 2 : 1;
    return std::min(index + 1, json.size());
}

} // namespace

void appendQuoted(std::string& json, std::string_view text)
{
    json += '"';
    for (const char byte : text)
        appendEscaped(json, byte);
    json += '"';
}

std::string withoutSpaces(std::string_view json)
{
    std::string result;
    for (std::size_t index = 0; index < json.size();) {
        const std::size_t end = json[index] == '"' ? endOfQuoted(json, index) : index + 1;
        if (std::string_view(" \t\r\n").find(json[index]) == std::string_view::npos)
            result.append(json, index, end - index);
        index = end;
    }
    return result;
}

void JsonWriter::name(std::string_view text)
{
    startValue();
    appendQuoted(written, text);
    written += ": ";
    afterName = true;
}

void JsonWriter::text(std::string_view value)
{
    startValue();
    appendQuoted(written, value);
}

void JsonWriter::whole(std::int64_t value)
{
    startValue();
    written += std::to_string(value);
}

void JsonWriter::number(double value)
{
    startValue();
    yyjson_val source{};
    yyjson_set_real(&source, value);
    std::array<char, 40> digits{};
    if (const char* end = yyjson_write_number(&source, digits.data()))
        written.append(digits.data(), static_cast<std::size_t>(end - digits.data()));
    else
        written += "null";
}

void JsonWriter::flag(bool value)
{
    startValue();
    written += value ? "true" : "false";
}

void JsonWriter::nothing()
{
    startValue();
    written += "null";
}

void JsonWriter::compact(std::string_view json, std::size_t mostSize)
{
    for (std::size_t index = 0; index < json.size() && size() <= mostSize;) {
        const char byte = json[index];
        if (byte == '{' || byte == '[') {
            begin(byte);
            ++index;
        } else if (byte == '}' || byte == ']') {
            end(byte);
            ++index;
        } else if (byte == ',') {
            ++index;
        } else if (byte == ':') {
            written += ": ";
            afterName = true;
            ++index;
        } else {
            startValue();
            const std::size_t stop =
                byte == '"' ? endOfQuoted(json, index) : std::min(json.find_first_of(",]}", index), json.size());
            written.append(json, index, stop - index);
            index = stop;
        }
    }
}

std::string JsonWriter::take() &&
{
    written += '\n';
    return std::move(written);
}

void JsonWriter::begin(char bracket)
{
    startValue();
    written += bracket;
    deepest = std::max(deepest, ++level);
    afterValue = false;
}

void JsonWriter::end(char bracket)
{
    --level;
    if (afterValue)
        startLine();
    written += bracket;
    afterValue = true;
}

void JsonWriter::startValue()
{
    if (!afterName && level > 0) {
        if (afterValue)
            written += ',';
        startLine();
    }
    afterName = false;
    afterValue = true;
}

void JsonWriter::startLine()
{
    written += '\n';
    written.append(static_cast<std::size_t>(std::max(level, 0)) * 2, ' ');
}

} // namespace iconsequence
