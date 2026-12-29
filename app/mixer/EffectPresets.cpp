#include "EffectPresets.h"

namespace iconsequence::mixer {

bool haveSameSettings(const Effect& one, const Effect& other)
{
    const auto switchedOn = [](Effect effect) {
        std::visit(
            [](auto& kind) {
                if constexpr (!std::is_same_v<decltype(kind), NoEffect&>)
                    kind.isOn = true;
            },
            effect);
        return effect;
    };
    return switchedOn(one) == switchedOn(other);
}

juce::String PresetInUse::shownName() const
{
    return preset == nullptr ? juce::String{"No preset"} : preset->name + (isChanged ? " (changed)" : "");
}

PresetInUse presetInUse(const Song& song, int place, const std::optional<Identity>& lastSeen)
{
    const auto& effect = song.effects.at(static_cast<size_t>(place));
    const auto& presets = defaultPresetsFor(effect);
    const auto numbered = [&](const std::optional<Identity>& id) {
        const auto found = std::ranges::find_if(presets, [&](const EffectPreset& preset) { return preset.id == id; });
        return found == presets.end() ? nullptr : &*found;
    };
    const auto isAsIn = [&](const EffectPreset& preset) { return haveSameSettings(preset.settings, effect); };
    const auto* chosen = numbered(song.effectPresets.value.at(static_cast<size_t>(place)));
    if (chosen == nullptr) {
        if (const auto same = std::ranges::find_if(presets, isAsIn); same != presets.end())
            return {&*same};
        chosen = numbered(lastSeen);
    }
    return {chosen, chosen != nullptr && !isAsIn(*chosen)};
}

const EffectPreset* nextPreset(const Effect& effect, const PresetInUse& now, int direction)
{
    const auto& presets = defaultPresetsFor(effect);
    if (presets.empty())
        return nullptr;
    const auto count = static_cast<int>(presets.size());
    // Without one to go on from, forwards starts at the first one and backwards at the last.
    const auto from = now.preset != nullptr ? static_cast<int>(now.preset - presets.data()) : (direction > 0 ? -1 : 0);
    return &presets[static_cast<size_t>(juce::negativeAwareModulo(from + direction, count))];
}

} // namespace iconsequence::mixer
