#include "songfile/format/ColourText.h"

#include <cstddef>

namespace iconsequence {

namespace {

constexpr std::string_view digits = "0123456789abcdef";

std::optional<int> readDigit(char digit)
{
    const char small = digit >= 'A' && digit <= 'F' ? static_cast<char>(digit - 'A' + 'a') : digit;
    const std::size_t value = digits.find(small);
    return value == std::string_view::npos ? std::nullopt : std::optional(static_cast<int>(value));
}

std::optional<std::uint8_t> readPart(std::string_view two)
{
    const auto high = readDigit(two[0]);
    const auto low = readDigit(two[1]);
    if (!high || !low)
        return std::nullopt;
    return static_cast<std::uint8_t>(*high * 16 + *low);
}

} // namespace

std::string colourText(OwnColour colour)
{
    std::string text = "#";
    for (const int part : {colour.red, colour.green, colour.blue}) {
        text += digits[static_cast<std::size_t>(part / 16)];
        text += digits[static_cast<std::size_t>(part % 16)];
    }
    return text;
}

std::optional<OwnColour> readColour(std::string_view text)
{
    if (text.size() != 7 || text[0] != '#')
        return std::nullopt;
    const auto red = readPart(text.substr(1, 2));
    const auto green = readPart(text.substr(3, 2));
    const auto blue = readPart(text.substr(5, 2));
    if (!red || !green || !blue)
        return std::nullopt;
    return OwnColour{*red, *green, *blue};
}

} // namespace iconsequence
