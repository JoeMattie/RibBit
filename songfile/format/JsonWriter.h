#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace iconsequence {

/// Adds a text in quotes, with everything escaped that JSON wants escaped.
void appendQuoted(std::string& json, std::string_view text);

/// The same JSON without the spaces and line breaks between its parts.
std::string withoutSpaces(std::string_view json);

/// Writes JSON with one value on each line and two spaces of indent, the same on every computer.
class JsonWriter {
public:
    /// Inside an object, call this before each value.
    void name(std::string_view text);

    void beginObject() { begin('{'); }
    void endObject() { end('}'); }
    void beginList() { begin('['); }
    void endList() { end(']'); }

    void text(std::string_view value);
    void whole(std::int64_t value);
    void number(double value); ///< Must be finite. Reading it gives back exactly the same value.
    void flag(bool value);
    void nothing(); ///< Writes null.

    /// Adds JSON that has no spaces between its parts, with our line breaks and indents. It may break off once
    /// size() is above this limit.
    void compact(std::string_view json, std::size_t mostSize);

    std::size_t size() const { return written.size(); }
    int deepestLevel() const { return deepest; }

    /// Ends the file with a line break and hands it over.
    std::string take() &&;

private:
    void begin(char bracket);
    void end(char bracket);
    void startValue();
    void startLine();

    std::string written;
    int level = 0;
    int deepest = 0;
    bool afterName = false;
    bool afterValue = false;
};

} // namespace iconsequence
