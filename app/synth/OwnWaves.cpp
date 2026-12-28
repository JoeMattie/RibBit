#include "OwnWaves.h"
#include "synth/instruments/ControlTable.h"

#include <algorithm>

namespace iconsequence {

namespace {
const std::string folderOfWaves = "Waves";

ControlValues settingsWithOnly(const DrawnWave& wave)
{
    return {{std::string{controlInfo(Control::waveform).id}, std::string{drawnWaveform}},
            {std::string{drawnWaveSetting}, wave}};
}

// Whether every other setting is as in a new sound. One that was read from a file has them all.
bool hasOnlyItsWave(const Instrument& sound)
{
    return !hasOtherOscillators(sound) && std::ranges::all_of(sound.controls, [](const auto& setting) {
        const auto& [id, value] = setting;
        const auto control = findControl(id);
        if (!control)
            return id == drawnWaveSetting;
        const auto& info = controlInfo(*control);
        return valueFrom(info, value)
            == (*control == Control::waveform ? static_cast<double>(Waveform::drawn) : info.defaultValue);
    });
}
} // namespace

const DrawnWave* ownWaveIn(const OwnPreset& preset)
{
    const auto isWave = isFolderOfWaves(preset.folder) && preset.sound.controls.contains("waveform")
        && hasOnlyItsWave(preset.sound);
    return isWave ? drawnWaveIn(preset.sound.controls) : nullptr;
}

OwnPreset asOwnWave(const DrawnWave& wave)
{
    return {.sound = {.name = wave.name, .controls = settingsWithOnly(wave)}, .folder = folderOfWaves};
}

OwnPresetId idOfOwnWave(const std::string& name)
{
    return {name, folderOfWaves};
}

bool isFolderOfWaves(const std::string& folder)
{
    return isSameName(folder, folderOfWaves);
}

const std::vector<Preset>& builtInWaves()
{
    static const auto waves = [] {
        std::vector<Preset> made;
        for (const auto& wave : controlInfo(Control::waveform).choices)
            made.push_back({.purpose = {}, .sound = {.name = std::string{wave.name}}});
        return made;
    }();
    return waves;
}

} // namespace iconsequence
