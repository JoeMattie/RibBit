#pragma once

#include "core/edit/Command.h"

namespace iconsequence {

// An effect moves from any place to any other. Places count as in Racks.h.

/// Whether moveEffect() can do it, and why not. Quick enough to ask for every place whenever the mouse moves.
Status checkEffectMove(const Song& song, int from, int to);

/// Into an empty place, the effect moves. When another effect stands there, the two change places.
///
/// Its settings, its preset and what automation notes change of it go along, in all patterns. Among FX 1 to 8, so do
/// the amounts of all tracks and Song::effectGoals, and only the order changes. From and to another rack the amounts
/// stay where they are, because only FX 1 to 8 have any, and the goals of and to the effect become ToMaster.
///
/// What automation notes still hold for an effect that is gone from the one place goes to the other in return. So
/// nothing is lost or begins to change another effect, and moving back gives the same song again, but for the goals
/// that another rack has not got.
///
/// A pattern may stand in several rows and change an effect of its own four tracks in each. When that effect moves in
/// one row only, this row gets a copy with a number of its own, as when Instrument Track Lock Mode goes off.
Command moveEffect(int from, int to);

} // namespace iconsequence
