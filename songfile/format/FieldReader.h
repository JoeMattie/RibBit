#pragma once

#include "core/model/Values.h"
#include "songfile/format/JsonTree.h"
#include "songfile/format/NameList.h"

#include <array>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace iconsequence {

/// Reads the fields of one object by the rules that every field follows, and remembers what was not right.
/// The names it returns point into the file or into the program, so the JsonTree must still be there.
class FieldReader {
public:
    static constexpr std::size_t mostFields = 13;

    /// Any value may be given. One that is not an object has no fields, and counts as one repair.
    FieldReader(JsonValue object, std::initializer_list<std::string_view> known);

    /// For a field that may be missing without being damaged.
    bool has(std::string_view name) { return find(name)->value.exists(); }

    /// Whatever the field holds. When a name appears twice, the first one counts.
    JsonValue any(std::string_view name);

    /// No value at all when the field is missing or of another kind.
    JsonValue list(std::string_view name);
    JsonValue object(std::string_view name);

    std::string text(std::string_view name, int mostCharacters, std::string_view fallback);
    bool flag(std::string_view name, bool fallback);

    /// Six hexadecimal digits, as in "#37c971". The field may be missing, and a wrong one counts as if it were.
    std::optional<OwnColour> colour(std::string_view name);

    /// A whole number, moved to the nearest one that Number allows.
    template <typename Number>
    Number bounded(std::string_view name, Number fallback)
    {
        return Number(nearest(name, Number::lowest, Number::highest).value_or(fallback.value()));
    }

    /// The same without a default.
    std::optional<int> nearest(std::string_view name, int lowest, int highest);

    /// A whole number that has to be right, such as a place in the grid. Nothing when it is not.
    std::optional<int> exact(std::string_view name, int lowest, int highest);

    void markRepaired(std::string_view name) { repairedNames.add(name); }

    const NameList& repaired() const { return repairedNames; }
    const NameList& missing() const { return missingNames; } ///< Only those that were asked for.
    const NameList& unknown() const { return unknownNames; }
    NameList takeUnknown() { return std::exchange(unknownNames, {}); }
    bool clean() const { return repairedNames.empty() && missingNames.empty() && unknownNames.empty(); }

private:
    struct Field {
        std::string_view name;
        JsonValue value;
    };

    Field* find(std::string_view name);
    std::optional<double> rounded(std::string_view name);

    std::array<Field, mostFields> fields{};
    std::size_t fieldCount = 0;
    bool isObject = true;
    NameList repairedNames;
    NameList missingNames;
    NameList unknownNames;
};

} // namespace iconsequence
