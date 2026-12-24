#pragma once

#include <string>
#include <string_view>

namespace iconsequence {

/// The first characters of a UTF-8 text, never half a character.
std::string_view firstCharacters(std::string_view text, int count);

/// The text with a replacement character for each byte that is not UTF-8. JSON cannot hold such bytes, and a
/// song must not become impossible to save because of one.
std::string validText(std::string_view text);

} // namespace iconsequence
