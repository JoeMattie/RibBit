#pragma once

#include "core/model/Instrument.h"
#include "songfile/format/SoundRules.h"

#include <string>

namespace iconsequence {

// In the app, a pulse is the wave "pulse" with the setting "width" in percent. Releases before that setting had four
// waves of fixed widths instead: "square" with 50, "pulse_25" with 25, "pulse_12" with 12.5 and "pulse_6" with 6.25.
//
// A file still names one of these four, the nearest. It has "width" too when that is another one, and only then it
// counts as a newer file. So all older songs are written as before, and older releases play the nearest wave that they
// have. They keep "width" without knowing it, also when a person chooses another wave there. So "width" counts only
// where the file names the wave that is the nearest to it.

using SoundSettings = decltype(Instrument::controls);

/// Whether this is the wave setting, and the value one of the four old names.
bool isOldPulse(const SettingRule& rule, const ControlValue& value);

/// Puts "pulse" in place of an old name, and gives a sound the width that it has after saving and opening. The other
/// waves do not use it, so there it goes back to the usual one. All settings must be there, and fit.
void finishPulse(SoundSettings& settings, const SoundRules& rules);

/// How the wave of a finished sound stands in a file.
class WaveInFile {
public:
    explicit WaveInFile(const SoundSettings& settings);

    /// Whether the sound has a width that the name of the wave does not tell.
    bool hasWidth() const { return ownWidth; }

    /// The width that the name does tell.
    bool leavesOut(const std::string& id) const;
    const ControlValue& valueOf(const std::string& id, const ControlValue& inApp) const;

private:
    ControlValue wave;
    bool ownWidth = false;
    bool usualWidth = false;
};

} // namespace iconsequence
