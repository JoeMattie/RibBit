#pragma once

#include "core/model/Song.h"
#include "core/playback/PlayOrder.h"

#include <optional>

namespace iconsequence {

/// The stop that ends the note here and no other one, wherever the pattern of the stop plays. Empty when anything else
/// comes before it, such as a glide. The song goes on from pattern to pattern by these options, but a note that needs
/// the stop only when the whole song plays counts as well.
std::optional<PlayPosition> ownStopOf(const Song&, int track, const PlayPosition& note, const PlayOptions&);

} // namespace iconsequence
