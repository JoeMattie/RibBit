#pragma once

#include "core/edit/Command.h"

namespace iconsequence {

Command renameSong(std::string name);
Command setTempo(Tempo tempo);
Command setShuffle(Shuffle shuffle);
Command setTrackVolume(int track, Volume volume);

/// Adds an empty pattern and plays it at this place in the order.
/// Its id is what song().nextPatternId was before the command.
Command addPattern(int orderIndex);

/// Adds a copy of a pattern, with its own id, and plays it at this place in the order.
Command copyPattern(PatternId pattern, int orderIndex);

/// Removes a pattern and every place it plays.
Command removePattern(PatternId pattern);

/// These change only the playing order. The first place is 0.
Command insertInOrder(int orderIndex, PatternId pattern);
Command removeFromOrder(int orderIndex);
Command moveInOrder(int fromIndex, int toIndex);

} // namespace iconsequence
