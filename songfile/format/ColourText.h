#pragma once

#include "core/model/Values.h"

#include <optional>
#include <string>
#include <string_view>

namespace iconsequence {

/// A colour as it stands in a file, such as "#37c971".
std::string colourText(OwnColour colour);

/// Nothing when the text is not a colour. Capital letters are fine.
std::optional<OwnColour> readColour(std::string_view text);

} // namespace iconsequence
