#pragma once

#include "core/model/Song.h"

#include <string_view>

namespace iconsequence {

/// What the place of a kept sound is called in a file. The other places have no name there.
constexpr std::string_view nameInFile(SoundOrigin::Place place)
{
    switch (place) {
    case SoundOrigin::Place::own: return "own";
    case SoundOrigin::Place::song: return "song";
    case SoundOrigin::Place::unknown:
    case SoundOrigin::Place::none: break;
    }
    return {};
}

} // namespace iconsequence
