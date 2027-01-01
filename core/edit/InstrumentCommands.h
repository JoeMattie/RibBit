#pragma once

#include "core/edit/Command.h"

#include <cstddef>

namespace iconsequence {

/// Adds an instrument after the last one. Its number is then the size of song().instruments, and has its default colour,
/// also when the instrument is a copy of one with another colour.
Command addInstrument(Instrument instrument);

/// Swaps in a whole instrument, such as a loaded preset. Notes that use the number play the new one.
/// The number keeps its colour.
Command replaceInstrument(InstrumentNumber number, Instrument instrument);

/// Removes the last instrument. Any other is refused, because the numbers after it would shift under
/// the notes that use them. Notes of the removed one stay, and are silent until its number exists again.
Command removeInstrument(InstrumentNumber number);

Command assignPad(PadNumber pad, InstrumentNumber number);

Command renameInstrument(InstrumentNumber number, std::string name);

/// Nothing brings back the default colour of the number.
Command setInstrumentColour(InstrumentNumber number, std::optional<OwnColour> colour);

/// Marks a drum sound, which transpose can leave alone.
Command setInstrumentDrum(InstrumentNumber number, bool isDrum);

/// Sets a knob to a number, or a choice to the id of one, such as "square". The controls and their
/// choices are listed in synth/instruments/ControlTable.h.
Command setInstrumentControl(InstrumentNumber number, std::string control, ControlValue value);
/// The same for any plain number, because a ControlValue cannot be made from a whole one such as 12.
Command setInstrumentControl(InstrumentNumber number, std::string control, double value);
/// The same for oscillator 2 to 4. Refused for one that was never on, because it has no settings yet.
Command setOscillatorControl(InstrumentNumber number, int oscillator, std::string control, ControlValue value);

/// Gives one oscillator exactly these settings, 0 for the first. The first one's must have those of the whole sound too.
Command setOscillator(InstrumentNumber number, std::size_t oscillator, ControlValues settings);

} // namespace iconsequence
