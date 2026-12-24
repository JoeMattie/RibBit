#include "songfile/format/CleanText.h"

#include <cstddef>

namespace iconsequence {

namespace {

constexpr std::string_view replacement = "\xef\xbf\xbd";

/// How many bytes the character at the start of this text takes, or 0 when it is not UTF-8.
std::size_t characterLength(std::string_view text)
{
    const auto byte = [&](std::size_t index) {
        return index < text.size() ? static_cast<unsigned char>(text[index]) : 0U;
    };
    const auto continues = [&](std::size_t index) { return (byte(index) & 0xc0U) == 0x80U; };
    const unsigned first = byte(0);
    if (first < 0x80)
        return 1;
    if (first >= 0xc2 && first <= 0xdf)
        return continues(1) ? 2 : 0;
    if ((first & 0xf0U) == 0xe0) {
        const bool tooLong = first == 0xe0 && byte(1) < 0xa0;
        const bool surrogate = first == 0xed && byte(1) > 0x9f;
        return continues(1) && continues(2) && !tooLong && !surrogate ? 3 : 0;
    }
    if (first >= 0xf0 && first <= 0xf4) {
        const bool tooLong = first == 0xf0 && byte(1) < 0x90;
        const bool tooHigh = first == 0xf4 && byte(1) > 0x8f;
        return continues(1) && continues(2) && continues(3) && !tooLong && !tooHigh ? 4 : 0;
    }
    return 0;
}

} // namespace

std::string_view firstCharacters(std::string_view text, int count)
{
    std::size_t end = 0;
    for (int taken = 0; taken < count && end < text.size(); ++taken)
        do
            ++end;
        while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xc0) == 0x80);
    return text.substr(0, end);
}

std::string validText(std::string_view text)
{
    std::string result;
    while (!text.empty()) {
        const std::size_t length = characterLength(text);
        result += length > 0 ? text.substr(0, length) : replacement;
        text.remove_prefix(length > 0 ? length : 1);
    }
    return result;
}

} // namespace iconsequence
