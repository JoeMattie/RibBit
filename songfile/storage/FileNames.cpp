#include "songfile/storage/FileNames.h"

#include "songfile/format/CleanText.h"

#include <algorithm>
#include <array>
#include <random>
#include <utility>

namespace iconsequence {

namespace {

constexpr int mostCharacters = 100;

/// On some drives a Mac keeps what it knows about "x" in a second file, "._x".
constexpr std::string_view hiddenOnMac = "._";

bool canBeInName(char letter)
{
    constexpr std::string_view forbidden = "<>:\"/\\|?*";
    return static_cast<unsigned char>(letter) >= 0x20 && letter != 0x7f && forbidden.find(letter) == std::string_view::npos;
}

std::string_view withoutEnd(std::string_view name)
{
    const std::size_t last = name.find_last_not_of(" .");
    return last == std::string_view::npos ? std::string_view() : name.substr(0, last + 1);
}

/// Windows keeps these for devices, also with something after a point, as in "NUL.old".
bool isReserved(std::string_view name)
{
    constexpr std::array<std::string_view, 6> words{"con", "prn", "aux", "nul", "conin$", "conout$"};
    constexpr std::array<std::string_view, 13> numbers{"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "¹", "²", "³"};
    const std::string small = withSmallLetters(name);
    const bool isPort = small.starts_with("com") || small.starts_with("lpt");
    return std::ranges::find(words, small) != words.end() ||
           (isPort && std::ranges::find(numbers, std::string_view(small).substr(3)) != numbers.end());
}

/// The part of a name that Windows looks at when it looks for a device.
std::string_view deviceIn(std::string_view name)
{
    return withoutEnd(name.substr(0, name.find('.')));
}

/// How many bytes the UTF-8 character at start takes, and its value. Zero when the bytes are not UTF-8.
std::size_t characterAt(std::string_view text, std::size_t start, char32_t& character)
{
    const auto byte = [&](std::size_t index) {
        return index < text.size() ? static_cast<unsigned char>(text[index]) : 0U;
    };
    const auto continues = [&](std::size_t index) { return (byte(index) & 0xc0U) == 0x80U; };
    const unsigned first = byte(start);
    if (first < 0x80) {
        character = static_cast<char32_t>(first);
        return 1;
    }
    if (first >= 0xc2 && first <= 0xdf) {
        if (!continues(start + 1))
            return 0;
        character = static_cast<char32_t>(((first & 0x1fU) << 6) | (byte(start + 1) & 0x3fU));
        return 2;
    }
    if ((first & 0xf0U) == 0xe0) {
        const bool tooLong = first == 0xe0 && byte(start + 1) < 0xa0;
        const bool surrogate = first == 0xed && byte(start + 1) > 0x9f;
        if (!continues(start + 1) || !continues(start + 2) || tooLong || surrogate)
            return 0;
        character = static_cast<char32_t>(((first & 0x0fU) << 12) | ((byte(start + 1) & 0x3fU) << 6) |
                                          (byte(start + 2) & 0x3fU));
        return 3;
    }
    if (first >= 0xf0 && first <= 0xf4) {
        const bool tooLong = first == 0xf0 && byte(start + 1) < 0x90;
        const bool tooHigh = first == 0xf4 && byte(start + 1) > 0x8f;
        if (!continues(start + 1) || !continues(start + 2) || !continues(start + 3) || tooLong || tooHigh)
            return 0;
        character = static_cast<char32_t>(((first & 0x07U) << 18) | ((byte(start + 1) & 0x3fU) << 12) |
                                          ((byte(start + 2) & 0x3fU) << 6) | (byte(start + 3) & 0x3fU));
        return 4;
    }
    return 0;
}

bool isValidText(std::string_view text)
{
    for (std::size_t at = 0; at < text.size();) {
        char32_t character = 0;
        const std::size_t length = characterAt(text, at, character);
        if (length == 0)
            return false;
        at += length;
    }
    return true;
}

int compareBytes(std::string_view one, std::string_view other)
{
    const std::size_t common = std::min(one.size(), other.size());
    for (std::size_t at = 0; at < common; ++at) {
        const auto left = static_cast<unsigned char>(one[at]);
        const auto right = static_cast<unsigned char>(other[at]);
        if (left != right)
            return left < right ? -1 : 1;
    }
    if (one.size() == other.size())
        return 0;
    return one.size() < other.size() ? -1 : 1;
}

} // namespace

std::string withSmallLetters(std::string_view text)
{
    std::string small(text);
    for (char& letter : small)
        if (letter >= 'A' && letter <= 'Z')
            letter = static_cast<char>(letter - 'A' + 'a');
    return small;
}

std::string fileNameFor(std::string_view title, std::string_view fallback)
{
    std::string name = validText(title);
    std::ranges::replace_if(name, [](char letter) { return !canBeInName(letter); }, '-');
    name = withoutEnd(name);
    if (name.empty())
        name = fallback;
    if (name.starts_with(hiddenOnMac))
        name[0] = '-';
    if (const std::string_view device = deviceIn(name); isReserved(device))
        name.insert(device.size(), "_");
    return std::string(withoutEnd(firstCharacters(name, mostCharacters)));
}

std::optional<NameProblem> problemWithName(std::string_view name)
{
    if (name.find_first_not_of(' ') == std::string_view::npos)
        return NameProblem::empty;
    if (!std::ranges::all_of(name, canBeInName) || validText(name) != name)
        return NameProblem::forbiddenSign;
    if (withoutEnd(name) != name)
        return NameProblem::badEnd;
    if (isReserved(deviceIn(name)))
        return NameProblem::reserved;
    if (name.starts_with(hiddenOnMac))
        return NameProblem::hiddenOnMac;
    if (firstCharacters(name, mostCharacters) != name)
        return NameProblem::tooLong;
    return std::nullopt;
}

bool isPathTooLong(const std::filesystem::path& path)
{
    return path.native().size() > longestPath;
}

bool isNameBefore(std::string_view one, std::string_view other)
{
    const bool oneIsText = isValidText(one);
    const bool otherIsText = isValidText(other);
    if (oneIsText != otherIsText)
        return oneIsText;
    if (oneIsText) {
        if (const int order = compareNamesForOrder(one, other); order != 0)
            return order < 0;
    }
    return compareBytes(one, other) < 0;
}

std::string randomLetters()
{
    std::random_device random;
    std::string letters;
    for (int count = 0; count < 8; ++count)
        letters += static_cast<char>('a' + random() % 26);
    return letters;
}

bool isNamedLike(const FileKind& kind, std::string_view fileName)
{
    return withSmallLetters(fileName).ends_with(kind.ending) && !fileName.starts_with(hiddenOnMac);
}

} // namespace iconsequence
