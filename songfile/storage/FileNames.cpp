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

void addCharacter(std::string& text, char32_t character)
{
    if (character < 0x80) {
        text += static_cast<char>(character);
    } else if (character < 0x800) {
        text += static_cast<char>(0xc0U | (character >> 6));
        text += static_cast<char>(0x80U | (character & 0x3fU));
    } else if (character < 0x10000) {
        text += static_cast<char>(0xe0U | (character >> 12));
        text += static_cast<char>(0x80U | ((character >> 6) & 0x3fU));
        text += static_cast<char>(0x80U | (character & 0x3fU));
    } else {
        text += static_cast<char>(0xf0U | (character >> 18));
        text += static_cast<char>(0x80U | ((character >> 12) & 0x3fU));
        text += static_cast<char>(0x80U | ((character >> 6) & 0x3fU));
        text += static_cast<char>(0x80U | (character & 0x3fU));
    }
}

/// The plain Latin letter that this small letter with an accent stands for, with more than one letter for a few.
bool addLatinBase(std::string& text, char32_t letter)
{
    if (letter == 0x00e6) {
        text += "ae";
        return true;
    }
    if (letter == 0x0153) {
        text += "oe";
        return true;
    }
    if (letter == 0x00df) {
        text += "ss";
        return true;
    }
    if (letter == 0x0133) {
        text += "ij";
        return true;
    }
    if ((letter >= 0x00e0 && letter <= 0x00e5) || letter == 0x0101 || letter == 0x0103 || letter == 0x0105) {
        text += 'a';
        return true;
    }
    if (letter == 0x00e7 || letter == 0x0107 || letter == 0x0109 || letter == 0x010b || letter == 0x010d) {
        text += 'c';
        return true;
    }
    if (letter == 0x00f0 || letter == 0x010f || letter == 0x0111) {
        text += 'd';
        return true;
    }
    if ((letter >= 0x00e8 && letter <= 0x00eb) || letter == 0x0113 || letter == 0x0115 || letter == 0x0117 ||
        letter == 0x0119 || letter == 0x011b) {
        text += 'e';
        return true;
    }
    if (letter == 0x011d || letter == 0x011f || letter == 0x0121 || letter == 0x0123) {
        text += 'g';
        return true;
    }
    if (letter == 0x0125 || letter == 0x0127) {
        text += 'h';
        return true;
    }
    if ((letter >= 0x00ec && letter <= 0x00ef) || letter == 0x0129 || letter == 0x012b || letter == 0x012d ||
        letter == 0x012f || letter == 0x0131) {
        text += 'i';
        return true;
    }
    if (letter == 0x0135) {
        text += 'j';
        return true;
    }
    if (letter == 0x0137 || letter == 0x0138) {
        text += 'k';
        return true;
    }
    if (letter == 0x013a || letter == 0x013c || letter == 0x013e || letter == 0x0140 || letter == 0x0142) {
        text += 'l';
        return true;
    }
    if (letter == 0x00f1 || letter == 0x0144 || letter == 0x0146 || letter == 0x0148 || letter == 0x0149 ||
        letter == 0x014b) {
        text += 'n';
        return true;
    }
    if ((letter >= 0x00f2 && letter <= 0x00f6) || letter == 0x00f8 || letter == 0x014d || letter == 0x014f ||
        letter == 0x0151) {
        text += 'o';
        return true;
    }
    if (letter == 0x0155 || letter == 0x0157 || letter == 0x0159) {
        text += 'r';
        return true;
    }
    if (letter == 0x015b || letter == 0x015d || letter == 0x015f || letter == 0x0161 || letter == 0x017f) {
        text += 's';
        return true;
    }
    if (letter == 0x00fe) {
        text += "th";
        return true;
    }
    if (letter == 0x0163 || letter == 0x0165 || letter == 0x0167) {
        text += 't';
        return true;
    }
    if ((letter >= 0x00f9 && letter <= 0x00fc) || letter == 0x0169 || letter == 0x016b || letter == 0x016d ||
        letter == 0x016f || letter == 0x0171 || letter == 0x0173) {
        text += 'u';
        return true;
    }
    if (letter == 0x0175) {
        text += 'w';
        return true;
    }
    if (letter == 0x00fd || letter == 0x00ff || letter == 0x0177) {
        text += 'y';
        return true;
    }
    if (letter == 0x017a || letter == 0x017c || letter == 0x017e) {
        text += 'z';
        return true;
    }
    return false;
}

/// For the order of names: small letters, letters with an accent as their plain letter, and no accent of its own.
std::string foldedForOrder(std::string_view text)
{
    std::string folded;
    folded.reserve(text.size());
    for (std::size_t at = 0; at < text.size();) {
        char32_t character = 0;
        const std::size_t length = characterAt(text, at, character);
        if (length == 0) {
            folded += text[at++];
            continue;
        }
        if (character < 0x80) {
            const char letter = static_cast<char>(character);
            folded += letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
            at += length;
            continue;
        }
        if (character >= 0x0300 && character <= 0x036f) {
            at += length;
            continue;
        }
        if (character >= 0x00c0 && character <= 0x00de && character != 0x00d7) {
            character += 0x20;
        } else if (character == 0x0178) {
            character = 0x00ff;
        } else if ((character >= 0x0100 && character <= 0x0137 && character % 2 == 0) ||
                   (character >= 0x0139 && character <= 0x0148 && character % 2 == 1) ||
                   (character >= 0x014a && character <= 0x0177 && character % 2 == 0) ||
                   (character >= 0x0179 && character <= 0x017d && character % 2 == 1)) {
            character += 1;
        } else if (character == 0x0130) {
            character = 0x0069;
        }
        if (addLatinBase(folded, character)) {
            at += length;
            continue;
        }
        if (character >= 0x0391 && character <= 0x03a9 && character != 0x03a2) {
            addCharacter(folded, character + 0x20);
            at += length;
            continue;
        }
        if (character >= 0x0400 && character <= 0x040f) {
            addCharacter(folded, character + 0x50);
            at += length;
            continue;
        }
        if (character >= 0x0410 && character <= 0x042f) {
            addCharacter(folded, character + 0x20);
            at += length;
            continue;
        }
        folded.append(text.substr(at, length));
        at += length;
    }
    return folded;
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
    const std::string small = foldedForOrder(one);
    const std::string otherSmall = foldedForOrder(other);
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
