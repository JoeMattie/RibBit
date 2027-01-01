#pragma once

#include "synth/instruments/Presets.h"

namespace iconsequence {

enum class Family { kick, snare, hat, bass, lead, pad };

const std::vector<Preset>& factoryPresets(Family);
const Instrument& factoryDefault(Family);

namespace factory {

std::vector<Preset> kick();
std::vector<Preset> snare();
std::vector<Preset> hat();
std::vector<Preset> bass();
std::vector<Preset> lead();
std::vector<Preset> pad();

} // namespace factory
} // namespace iconsequence
