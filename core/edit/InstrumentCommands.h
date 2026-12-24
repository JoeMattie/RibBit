#pragma once

#include "core/edit/Command.h"

namespace iconsequence {

/// Adds an instrument after the last one. There is no command to remove one, because the numbers of
/// the others would shift under the notes that use them.
Command addInstrument(Instrument instrument);

/// Swaps in a whole instrument, such as a loaded preset. Notes that use the number play the new one.
Command replaceInstrument(InstrumentNumber number, Instrument instrument);

Command renameInstrument(InstrumentNumber number, std::string name);

/// The control names are listed in synth/instruments/ControlTable.h.
Command setInstrumentControl(InstrumentNumber number, std::string control, double value);

} // namespace iconsequence
