#include "export/mp3/Id3Tag.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace iconsequence {

namespace {

using Bytes = std::vector<std::byte>;

constexpr char32_t replacement = 0xFFFD; // Stands for something that is not UTF-8.

void addText(Bytes& bytes, std::string_view text)
{
    for (const char character : text)
        bytes.push_back(static_cast<std::byte>(character));
}

/// Four bytes, the highest first. The size of the whole tag uses only 7 bits of each.
void addSize(Bytes& bytes, std::size_t size, int bitsPerByte)
{
    for (int place = 3; place >= 0; --place)
        bytes.push_back(static_cast<std::byte>(size >> (place * bitsPerByte) & ((1u << bitsPerByte) - 1)));
}

/// Takes the first character off the text.
char32_t takeCharacter(std::string_view& text)
{
    const auto first = static_cast<unsigned char>(text.front());
    text.remove_prefix(1);
    if (first < 0x80)
        return first;

    const int followers = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1;
    if (first < 0xC2 || first > 0xF4 || text.size() < static_cast<std::size_t>(followers))
        return replacement;
    char32_t character = first & (0x3Fu >> followers);
    for (int i = 0; i < followers; ++i) {
        const auto next = static_cast<unsigned char>(text[static_cast<std::size_t>(i)]);
        if ((next & 0xC0) != 0x80)
            return replacement;
        character = character << 6 | (next & 0x3Fu);
    }
    text.remove_prefix(static_cast<std::size_t>(followers));
    const bool isHalfOfPair = character >= 0xD800 && character < 0xE000;
    return isHalfOfPair || character > 0x10FFFF ? replacement : character;
}

void addUtf16(Bytes& bytes, std::uint32_t unit)
{
    bytes.push_back(static_cast<std::byte>(unit & 0xFF));
    bytes.push_back(static_cast<std::byte>(unit >> 8));
}

void addAsUtf16(Bytes& bytes, std::string_view text)
{
    while (!text.empty()) {
        const char32_t character = takeCharacter(text);
        if (character < 0x10000) {
            addUtf16(bytes, character);
        } else {
            addUtf16(bytes, 0xD800 + ((character - 0x10000) >> 10));
            addUtf16(bytes, 0xDC00 + ((character - 0x10000) & 0x3FF));
        }
    }
}

void addEntry(Bytes& entries, std::string_view name, const Bytes& content)
{
    addText(entries, name);
    addSize(entries, content.size(), 8);
    entries.insert(entries.end(), 2, std::byte{0});
    entries.insert(entries.end(), content.begin(), content.end());
}

void addCover(Bytes& entries, const Bytes& jpeg)
{
    constexpr std::byte end{0}, latinLetters{0}, frontCover{3};
    Bytes content{latinLetters};
    addText(content, "image/jpeg");
    content.insert(content.end(), {end, frontCover, end}); // The last one ends a description, which is empty.
    content.insert(content.end(), jpeg.begin(), jpeg.end());
    addEntry(entries, "APIC", content);
}

} // namespace

std::vector<std::byte> makeId3Tag(const SongTags& tags)
{
    Bytes entries;
    for (const auto& [name, text] : {std::pair{"TIT2", &tags.title}, std::pair{"TPE1", &tags.author}})
        if (!text->empty()) {
            Bytes content{std::byte{1}, std::byte{0xFF}, std::byte{0xFE}}; // UTF-16, with the lowest byte first.
            addAsUtf16(content, *text);
            addEntry(entries, name, content);
        }
    if (!tags.cover.empty())
        addCover(entries, tags.cover);
    if (entries.empty())
        return {};

    Bytes tag;
    addText(tag, "ID3");
    tag.insert(tag.end(), {std::byte{3}, std::byte{0}, std::byte{0}});
    addSize(tag, entries.size(), 7);
    tag.insert(tag.end(), entries.begin(), entries.end());
    return tag;
}

} // namespace iconsequence
