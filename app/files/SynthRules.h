#pragma once

#include "songfile/format/SoundRules.h"
#include "synth/instruments/ControlTable.h"

namespace iconsequence {

// What the song files must know about the synth's controls. songfile/ may not look at the synth itself.
SoundRules soundRulesOf(std::span<const ControlInfo> controls);

} // namespace iconsequence
