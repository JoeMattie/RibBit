#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace iconsequence {

using Sha256 = std::array<std::uint8_t, 32>;

/// SHA-256, as the standard FIPS 180-4 describes it.
Sha256 sha256Of(std::string_view bytes);

/// HMAC-SHA-256, as RFC 2104 describes it. Whoever does not have the key can neither calculate back from it nor try
/// which text fits. A checksum cannot do that: with some of them, anybody can calculate its key.
Sha256 keyedHashOf(std::string_view key, std::string_view bytes);

std::string inHex(const Sha256& hash);

} // namespace iconsequence
