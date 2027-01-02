#pragma once

#include "synth/instruments/Presets.h"

#include <span>

namespace iconsequence {

enum class Family { kick, snare, hat, crash, bass, lead, pad, arp };

struct FactoryFolder {
    const char* name;
    std::vector<Preset> presets;
};

std::span<const FactoryFolder> factoryFolders();
const std::vector<Preset>& factoryPresets(Family);
const Instrument& factoryDefault(Family);

namespace factory {

std::vector<Preset> kick();
std::vector<Preset> snare();
std::vector<Preset> hat();
std::vector<Preset> crash();
std::vector<Preset> bass();
std::vector<Preset> lead();
std::vector<Preset> pad();
std::vector<Preset> arp();

} // namespace factory
} // namespace iconsequence
