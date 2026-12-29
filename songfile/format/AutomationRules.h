#pragma once

#include "core/model/Automation.h"
#include "core/model/Song.h"
#include "core/support/Result.h"
#include "songfile/format/SoundRules.h"

#include <string_view>

namespace iconsequence {

/// The rule for the values that an automation note can give to a control, by its name in ControlChanges. A setting of an
/// instrument has the one that it has in a sound. Null for a control that this app does not have.
const SettingRule* ruleForControl(std::string_view name, const SoundRules& rules);

/// The version of a song in which an automation note first could give this value to this control. A release that does
/// not know the name or the value yet then says that the song is newer.
int versionOfChange(std::string_view name, const ControlValue& value);

/// Whether a value is of the kind that the control has. If not, makeFit() would put another one in its place, and an
/// automation note must not change anything that nobody chose.
bool isOfRightKind(const SettingRule& rule, const ControlValue& value);

/// Refuses an unknown change that is not JSON, since no app could read the file again.
Status findBrokenChange(const Song& song);

} // namespace iconsequence
