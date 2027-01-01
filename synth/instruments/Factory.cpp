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
#ifndef RIBBIT_HAS_Kick
std::vector<Preset> kick() { return original("Kick"); }
#endif
#ifndef RIBBIT_HAS_Snare
std::vector<Preset> snare() { return original("Snare"); }
#endif
#ifndef RIBBIT_HAS_Hat
std::vector<Preset> hat() { return original("Hat"); }
#endif
#ifndef RIBBIT_HAS_Bass
std::vector<Preset> bass() { return original("Round Bass"); }
#endif
#ifndef RIBBIT_HAS_Lead
std::vector<Preset> lead() { return original("Square Lead"); }
#endif
#ifndef RIBBIT_HAS_Pad
std::vector<Preset> pad() { return original("Major Pad"); }
#endif
} // namespace factory

const std::vector<Preset>& factoryPresets(Family family)
{
    static const std::array presets{factory::kick(), factory::snare(), factory::hat(),
                                    factory::bass(), factory::lead(), factory::pad()};
    return presets.at(static_cast<std::size_t>(family));
}

const Instrument& factoryDefault(Family family)
{
    return factoryPresets(family).front().sound;
}

} // namespace iconsequence
