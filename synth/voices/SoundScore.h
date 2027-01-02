#pragma once

#include "core/model/Instrument.h"

namespace iconsequence {

// Renders a fixed note to rank sounds from clean to rough. Run away from the audio and UI threads.
double soundScore(const Instrument&);

} // namespace iconsequence
