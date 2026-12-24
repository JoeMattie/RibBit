#pragma once

#include <algorithm>
#include <string_view>

namespace iconsequence {

/// How many characters a UTF-8 text has. One character may take up to four bytes, and only the first
/// of them does not look like 10xxxxxx.
constexpr int characterCount(std::string_view text)
{
    return static_cast<int>(
        std::ranges::count_if(text, [](char byte) { return (static_cast<unsigned char>(byte) & 0xc0) != 0x80; }));
}

} // namespace iconsequence
