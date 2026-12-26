#include "songfile/storage/KeyedHash.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <functional>

namespace iconsequence {

namespace {

constexpr std::size_t bytesInBlock = 64;

/// From the standard: the first 32 bits after the point of the cube roots of the first 64 primes.
constexpr std::array<std::uint32_t, 64> roundConstants{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

/// The same of the square roots of the first 8 primes.
constexpr std::array<std::uint32_t, 8> firstState{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                                  0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

/// The big end comes first.
std::uint32_t wordAt(std::string_view bytes, std::size_t start)
{
    std::uint32_t word = 0;
    for (const char byte : bytes.substr(start, 4))
        word = (word << 8) | static_cast<std::uint8_t>(byte);
    return word;
}

/// The names a to h, and those of the four mixes, are the ones in the standard.
void addBlock(std::array<std::uint32_t, 8>& state, std::string_view block)
{
    std::array<std::uint32_t, 64> words{};
    for (std::size_t at = 0; at < 16; ++at)
        words[at] = wordAt(block, 4 * at);
    for (std::size_t at = 16; at < words.size(); ++at) {
        const std::uint32_t early = words[at - 15];
        const std::uint32_t late = words[at - 2];
        const std::uint32_t sigma0 = std::rotr(early, 7) ^ std::rotr(early, 18) ^ (early >> 3);
        const std::uint32_t sigma1 = std::rotr(late, 17) ^ std::rotr(late, 19) ^ (late >> 10);
        words[at] = words[at - 16] + sigma0 + words[at - 7] + sigma1;
    }
    auto [a, b, c, d, e, f, g, h] = state;
    for (std::size_t at = 0; at < words.size(); ++at) {
        const std::uint32_t sum1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
        const std::uint32_t choice = (e & f) ^ (~e & g);
        const std::uint32_t first = h + sum1 + choice + roundConstants[at] + words[at];
        const std::uint32_t sum0 = std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
        const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
        h = g;
        g = f;
        f = e;
        e = d + first;
        d = c;
        c = b;
        b = a;
        a = first + sum0 + majority;
    }
    const std::array<std::uint32_t, 8> added{a, b, c, d, e, f, g, h};
    std::ranges::transform(state, added, state.begin(), std::plus{});
}

std::string textOfHash(const Sha256& hash)
{
    return {hash.begin(), hash.end()};
}

} // namespace

Sha256 sha256Of(std::string_view bytes)
{
    std::string all(bytes);
    all += '\x80';
    while (all.size() % bytesInBlock != bytesInBlock - 8)
        all += '\0';
    const std::uint64_t bits = 8 * static_cast<std::uint64_t>(bytes.size());
    for (int shift = 56; shift >= 0; shift -= 8)
        all += static_cast<char>((bits >> shift) & 0xff);

    std::array<std::uint32_t, 8> state = firstState;
    for (std::size_t start = 0; start < all.size(); start += bytesInBlock)
        addBlock(state, std::string_view(all).substr(start, bytesInBlock));

    Sha256 hash{};
    for (std::size_t at = 0; at < hash.size(); ++at)
        hash[at] = static_cast<std::uint8_t>((state[at / 4] >> (24 - 8 * (at % 4))) & 0xff);
    return hash;
}

Sha256 keyedHashOf(std::string_view key, std::string_view bytes)
{
    std::string block = key.size() > bytesInBlock ? textOfHash(sha256Of(key)) : std::string(key);
    block.resize(bytesInBlock, '\0');
    const auto mixedWith = [&](int mask) {
        std::string mixed = block;
        for (char& byte : mixed)
            byte = static_cast<char>(static_cast<std::uint8_t>(byte) ^ mask);
        return mixed;
    };
    return sha256Of(mixedWith(0x5c) + textOfHash(sha256Of(mixedWith(0x36).append(bytes))));
}

std::string inHex(const Sha256& hash)
{
    constexpr std::string_view digits = "0123456789abcdef";
    std::string text;
    for (const std::uint8_t byte : hash) {
        text += digits[byte >> 4];
        text += digits[byte & 0xf];
    }
    return text;
}

} // namespace iconsequence
