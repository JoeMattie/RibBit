#pragma once

#include "synth/instruments/WaveTable.h"

namespace iconsequence {

/// The waveforms an instrument can choose from, in the order of the choices in the control table.
enum class Waveform { sine, square, count };

/// Built the first time it is asked for, which allocates memory. So ask away from the sound thread.
/// Any thread may ask, and the table lasts as long as the program.
const WaveTable& waveTable(Waveform waveform);

} // namespace iconsequence
