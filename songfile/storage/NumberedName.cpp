#include "songfile/storage/NumberedName.h"

#include <charconv>
#include <system_error>

namespace iconsequence {

std::string NumberedName::with(std::uint64_t number) const
{
    return std::string(start) + std::to_string(number) + std::string(ending);
}

std::optional<std::uint64_t> NumberedName::numberIn(std::string_view name) const
{
    if (name.size() <= start.size() + ending.size() || !name.starts_with(start) || !name.ends_with(ending))
        return std::nullopt;
    name.remove_prefix(start.size());
    name.remove_suffix(ending.size());
    std::uint64_t number = 0;
    const auto read = std::from_chars(name.data(), name.data() + name.size(), number);
    return read.ec == std::errc{} && read.ptr == name.data() + name.size() ? std::optional(number) : std::nullopt;
}

} // namespace iconsequence
