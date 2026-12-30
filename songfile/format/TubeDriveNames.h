#pragma once

#include "core/model/TubeDrive.h"

#include <string_view>

namespace iconsequence {

/// What the mode of a tube drive is called in a file.
constexpr std::string_view nameInFile(TubeDrive::Mode mode)
{
    switch (mode) {
    case TubeDrive::Mode::tube: return "tube";
    case TubeDrive::Mode::tape: return "tape";
    case TubeDrive::Mode::transistor: return "transistor";
    }
    return {};
}

} // namespace iconsequence
