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

bool isDigit(char letter)
{
    return letter >= '0' && letter <= '9';
}

/// Takes the number away from the beginning of the text.
std::string_view takeNumber(std::string_view& text)
{
    text.remove_prefix(std::min(text.find_first_not_of('0'), text.size()));
    const std::string_view number = text.substr(0, text.find_first_not_of("0123456789"));
    text.remove_prefix(number.size());
    return number;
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
    const std::string small = withSmallLetters(one);
    const std::string otherSmall = withSmallLetters(other);
    std::string_view left = small;
    std::string_view right = otherSmall;
    while (!left.empty() && !right.empty()) {
        if (isDigit(left.front()) && isDigit(right.front())) {
            const std::string_view number = takeNumber(left);
            const std::string_view otherNumber = takeNumber(right);
            if (number != otherNumber)
                return std::pair(number.size(), number) < std::pair(otherNumber.size(), otherNumber);
            continue;
        }
        if (left.front() != right.front())
            return static_cast<unsigned char>(left.front()) < static_cast<unsigned char>(right.front());
        left.remove_prefix(1);
        right.remove_prefix(1);
    }
    return std::pair(left.size(), one) < std::pair(right.size(), other);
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
