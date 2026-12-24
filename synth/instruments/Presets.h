#pragma once

#include "core/model/Instrument.h"

#include <string_view>
#include <vector>

namespace iconsequence {

/// A sound that comes with the app. Using one copies it into the song.
struct Preset {
    std::string_view purpose; ///< A few words for the person.
    Instrument sound;
};

/// In the order to show them. The first is the plain sound of a new instrument.
const std::vector<Preset>& builtInPresets();

} // namespace iconsequence
