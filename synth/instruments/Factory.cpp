#include "synth/instruments/Factory.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {
[[maybe_unused]] std::vector<Preset> original(std::string_view name)
{
    const auto& presets = builtInPresets();
    auto original = *std::ranges::find(presets, name, [](const Preset& preset) { return preset.sound.name; });
    original.sound.name = "Classic " + original.sound.name;
    return {original};
}
} // namespace

namespace factory {
#if !__has_include("FactoryKick.cpp")
std::vector<Preset> kick() { return original("Kick"); }
#endif
#if !__has_include("FactorySnare.cpp")
std::vector<Preset> snare() { return original("Snare"); }
#endif
#if !__has_include("FactoryHat.cpp")
std::vector<Preset> hat() { return original("Hat"); }
#endif
#if !__has_include("FactoryBass.cpp")
std::vector<Preset> bass() { return original("Round Bass"); }
#endif
#if !__has_include("FactoryLead.cpp")
std::vector<Preset> lead() { return original("Square Lead"); }
#endif
#if !__has_include("FactoryPad.cpp")
std::vector<Preset> pad() { return original("Major Pad"); }
#endif
} // namespace factory

std::span<const FactoryFolder> factoryFolders()
{
    static const std::array folders{FactoryFolder{"Kick", factory::kick()}, FactoryFolder{"Snare", factory::snare()},
                                    FactoryFolder{"Hat", factory::hat()}, FactoryFolder{"Bass", factory::bass()},
                                    FactoryFolder{"Lead", factory::lead()}, FactoryFolder{"Pad", factory::pad()}};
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
