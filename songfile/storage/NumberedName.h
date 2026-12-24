#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace iconsequence {

/// Names of files that only the app uses, such as "copy-12.json".
struct NumberedName {
    std::string_view start;
    std::string_view ending;

    std::string with(std::uint64_t number) const;
    std::optional<std::uint64_t> numberIn(std::string_view name) const;
};

} // namespace iconsequence
