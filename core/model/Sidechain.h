#pragma once

#include "core/model/Pattern.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// The track that an effect listens to instead of what goes through it: its number, from 1. 0 is Off. It need not go
/// through the effect, and nobody has to hear it.
using Sidechain = Bounded<struct SidechainTag, 0, trackCount>;

} // namespace iconsequence
