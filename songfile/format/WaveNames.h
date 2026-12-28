#pragma once

#include "core/model/Instrument.h"
#include "songfile/format/SoundRules.h"

#include <string>
#include <string_view>

namespace iconsequence {

// In the app, a wave has the setting "width" in percent, and a pulse is the wave "pulse".
//
// Releases before that setting had four waves of fixed widths instead: "square" with 50, "pulse_25" with 25, "pulse_12"
// with 12.5 and "pulse_6" with 6.25. A file still names one of these four, the nearest. It has "width" too when that is
// another one. So all older songs are written as before, and older releases play the nearest wave that they have. They
// keep "width" without knowing it, also when a person chooses another wave there. So "width" counts only where the file
// names the wave that is the nearest to it.
//
// The width of any other wave came later. The releases in between set "width" back to 50 beside such a wave. So each
// wave has a name of its own for it, such as "sine_width", which they keep. It counts only beside that wave, because
// they keep it when a person chooses another one.

using SoundSettings = ControlValues;

/// Whether this is the wave setting, and the value one of the four old names.
bool isOldPulse(const SettingRule& rule, const ControlValue& value);

/// The rule for a setting of a file. A wave can have a name of its own for its width, such as "sine_width".
const SettingRule* ruleForName(std::string_view nameInFile, const SoundRules& rules);

/// Whether the sound does not use this setting of a file, because it is the width of another wave or its wave has none.
/// Nobody has to hear about it then, not even when its value is wrong.
bool isUnusedWidth(std::string_view nameInFile, std::string_view wave, const SoundRules& rules);

/// After reading all but the unused widths: puts the one that has the name of the wave in the place of "width".
void takeWidthOfWave(SoundSettings& settings, const SoundRules& rules);

/// Puts "pulse" in place of an old name, and gives a sound the width that it has after saving and opening. Waves without
/// a width, such as Hiss, do not use it, so there it goes back to the usual one. All settings must be there, and fit.
void finishWidth(SoundSettings& settings, const SoundRules& rules);

/// Where the file of a finished sound has its width.
enum class WidthInFile { inNameOfWave, besidePulse, besideOtherWave };
WidthInFile widthInFile(const SoundSettings& finished, const SoundRules& rules);

/// The settings of a finished sound with the names that they have in a file. Those that a file leaves out are gone.
/// `arpIsPlayed` is what ArpeggiatorUse says about the instrument.
SoundSettings settingsForFile(SoundSettings finished, const SoundRules& rules, bool arpIsPlayed);

} // namespace iconsequence
