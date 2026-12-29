#pragma once

#include "OwnPresets.h"
#include "synth/instruments/Presets.h"

namespace iconsequence {

// The drawn waves that a person keeps for every song.
//
// Each is one of the person's own sounds that has nothing but this wave, in a folder of its own beside the others. So
// its file is kept, copied and brought over like theirs.

// Whether something of this kind can be a wave. A preset for an effect cannot.
template <typename Content>
inline constexpr bool canBeWave = std::is_same_v<Content, Instrument>;

// Null for every other sound, wherever it is.
const DrawnWave* ownWaveIn(const OwnPreset&);
OwnPreset asOwnWave(const DrawnWave&);
OwnPresetId idOfOwnWave(const std::string& name);
bool isFolderOfWaves(const std::string& folder);

// The names of the others, as sounds.
const std::vector<Preset>& builtInWaves();

} // namespace iconsequence
