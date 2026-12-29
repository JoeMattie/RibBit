#include "EffectPresets.h"
#include "../synth/ToText.h"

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
    return preset ? toText(preset->name) + (isChanged ? " (changed)" : "") : juce::String{"No preset"};
}

std::vector<EffectPreset> EffectPresets::all() const
{
    auto presets = defaultPresetsFor(kind);
    for (const auto& folder : own.of(kind).folders())
        for (const auto& preset : own.of(kind).all())
            if (preset.folder == folder)
                presets.push_back({.name = preset.sound.name,
                                   .purpose = "Your own preset",
                                   .settings = preset.sound.settings,
                                   .folder = {SoundFolder::Kind::own, folder},
                                   .id = preset.number});
    return presets;
}

std::vector<SoundFolder> EffectPresets::folders() const
{
    std::vector<SoundFolder> folders{{SoundFolder::Kind::defaults}};
    for (auto& name : own.of(kind).folders())
        folders.push_back({SoundFolder::Kind::own, std::move(name)});
    return folders;
}

std::vector<EffectPreset> EffectPresets::in(const SoundFolder& folder) const
{
    auto presets = all();
    std::erase_if(presets, [&](const EffectPreset& preset) { return preset.folder != folder; });
    return presets;
}

PresetInUse EffectPresets::inUse(const Song& song, int place, const std::optional<SoundId>& lastSeen) const
{
    const auto& effect = effectIn(song, place);
    const auto presets = all();
    const auto first = [&](const auto& isIt) {
        const auto found = std::ranges::find_if(presets, isIt);
        return found == presets.end() ? std::nullopt : std::optional{*found};
    };
    const auto withId = [&](const SoundId& id) {
        return first([&](const EffectPreset& preset) { return preset.id == id; });
    };
    const auto isAsIn = [&](const EffectPreset& preset) { return haveSameSettings(preset.settings, effect); };

    const auto& inSong = song.effectPresets.value.at(static_cast<size_t>(place));
    const auto* picked = own.find(inSong);
    if (const auto chosen = picked != nullptr ? withId(picked->preset) : inSong ? withId(*inSong) : std::nullopt)
        return {chosen, !isAsIn(*chosen), picked != nullptr && picked->knows(chosen->settings)};
    if (const auto same = first(isAsIn))
        return {same};
    const auto seen = lastSeen && !inSong ? withId(*lastSeen) : std::nullopt; // Whoever deletes a chosen one has none.
    return {seen, seen.has_value()};
}

std::optional<EffectPreset> EffectPresets::next(const PresetInUse& now, const SoundFolder& folder, int direction) const
{
    const auto presets = in(folder);
    if (presets.empty())
        return std::nullopt;
    const auto count = static_cast<int>(presets.size());
    const auto found = std::ranges::find_if(
        presets, [&](const EffectPreset& preset) { return now.preset && preset.id == now.preset->id; });
    // Without one to go on from, forwards starts at the first one and backwards at the last.
    const auto from = found != presets.end() ? static_cast<int>(found - presets.begin()) : (direction > 0 ? -1 : 0);
    return presets[static_cast<size_t>(juce::negativeAwareModulo(from + direction, count))];
}

} // namespace iconsequence::mixer
