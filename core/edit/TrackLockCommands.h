#pragma once

#include "core/edit/Command.h"

namespace iconsequence {

// Nothing in app/ may use these before the song file stores Song::trackLock. See cmake/CheckLayers.cmake.

/// Switches Instrument Track Lock Mode on. When the song has fewer instruments than tracks, it gets the missing ones,
/// each with this sound.
Command switchTrackLockOn(Instrument startingSound);

/// Switches it off again. The song sounds the same: a pattern that stands in several rows stays in the topmost one, and
/// each other row gets a copy with a new number. Refused when the song would have too many patterns.
Command switchTrackLockOff();

} // namespace iconsequence
