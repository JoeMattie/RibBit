#pragma once

#include "app.h"

#include "export/mp3/Id3Tag.h"

#include <doctest/doctest.h>

#include <cstring>
#include <vector>

namespace iconsequence::test {

inline std::vector<char> tagFor(const SongTags& tags)
{
    std::vector<char> tag;
    for (const auto byte : makeId3Tag(tags))
        tag.push_back(static_cast<char>(byte));
    return tag;
}

// Everything in front of the sound, by the size that the file gives for it.
inline std::vector<char> tagOf(const std::vector<char>& mp3)
{
    REQUIRE(mp3.size() > 10);
    REQUIRE(std::memcmp(mp3.data(), "ID3", 3) == 0);
    int size = 0;
    for (int place = 6; place < 10; ++place)
        size = size * 128 + mp3[static_cast<size_t>(place)];
    REQUIRE(10 + size <= std::ssize(mp3));
    return {mp3.begin(), mp3.begin() + 10 + size};
}

// The picture that a player finds in the file. Not valid if there is none.
inline juce::Image coverIn(const std::vector<char>& mp3)
{
    const auto tag = tagOf(mp3);
    const std::string all{tag.begin(), tag.end()};
    const auto entry = all.find("APIC");
    if (entry == std::string::npos)
        return {};
    constexpr size_t head = 10, beforePicture = head + 14; // With what the entry says about the picture
    REQUIRE(entry + head + juce::ByteOrder::bigEndianInt(all.data() + entry + 4) == all.size());
    juce::MemoryInputStream jpeg{all.data() + entry + beforePicture, all.size() - entry - beforePicture, false};
    return juce::JPEGImageFormat{}.decodeImage(jpeg);
}

} // namespace iconsequence::test
