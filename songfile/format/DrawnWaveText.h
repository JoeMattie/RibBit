#pragma once

#include "core/model/Instrument.h"
#include "songfile/format/JsonTree.h"
#include "songfile/format/SoundRules.h"

#include <optional>
#include <string>

namespace iconsequence {

// In a file, a drawn wave is an object with its name and the list of its points, all of them whole numbers.

/// Whether the app that made the rules has drawn waves. One that does not keeps them like any newer setting.
bool knowsDrawnWaves(const SoundRules& rules);

/// Nothing unless it is exactly as this version writes it. Whatever a later version makes of it is then kept like any
/// newer setting.
std::optional<DrawnWave> drawnWaveFrom(JsonValue value);

/// JSON without spaces.
std::string drawnWaveText(const DrawnWave& wave);

/// Whether this rule is that of the waveform, and the sound chooses the drawn wave and has none.
bool lacksDrawnWave(const ControlValues& settings, const SoundRules& rules, const SettingRule& rule);

} // namespace iconsequence
