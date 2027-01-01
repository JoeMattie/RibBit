#include "synth/instruments/Factory.h"

#include <array>

namespace iconsequence {

std::span<const FactoryFolder> factoryFolders()
{
    static const std::array folders{FactoryFolder{"Kick", factory::kick()}, FactoryFolder{"Snare", factory::snare()},
                                    FactoryFolder{"Hat", factory::hat()}, FactoryFolder{"Crash", factory::crash()},
                                    FactoryFolder{"Bass", factory::bass()}, FactoryFolder{"Lead", factory::lead()},
                                    FactoryFolder{"Pad", factory::pad()}};
    return folders;
}

const std::vector<Preset>& factoryPresets(Family family)
{
    return factoryFolders()[static_cast<std::size_t>(family)].presets;
}

const Instrument& factoryDefault(Family family)
{
    return factoryPresets(family).front().sound;
}

} // namespace iconsequence
