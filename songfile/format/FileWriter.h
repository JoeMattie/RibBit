#pragma once

#include "core/model/Song.h"
#include "songfile/format/EffectText.h"
#include "songfile/format/SoundRules.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace iconsequence {

// Both take what finishedSong() or finishedSound() returned. Nothing comes back when it is over a limit.
// They measure a sound by the space it takes inside a song, where it sits one level deeper.
// They stop soon after a limit has been passed, so that a hostile sound cannot use up the memory.

/// The least that a setting of a finished sound can take in a song file.
std::size_t leastBytesInSong(std::string_view id, const ControlValue& value);

std::optional<std::string> writeFinishedSong(const Song& song, const SoundRules& rules);
std::optional<std::string> writeFinishedSound(const Instrument& sound, const SoundRules& rules);
/// The same for what finishedEffect() returned.
std::optional<std::string> writeFinishedPreset(const NamedEffect& preset);

} // namespace iconsequence
