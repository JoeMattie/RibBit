#pragma once

#include "core/edit/Command.h"
#include "core/model/EffectGoals.h"

namespace iconsequence {

// How an effect of FX 1 to 8 stands there: on Insert, or on Send and where to. goalOf() says it. Places count from 0.
//
// A preset leaves it alone, and moveEffect() takes it along. In the same step, an effect that leaves FX 1 to 8 or
// becomes another kind stands as usual again and goes to Master. What went into it goes to Master, too.

/// Whether setEffectGoal() can do it, and why not. An effect can go to Master, to four tracks and into every other one
/// that isOnSend(), but never in a circle. It need not stand on Send yet.
Status checkEffectGoal(const Song& song, int place, const EffectGoal& goal);

/// It stands on Send from then on, if it did not yet.
Command setEffectGoal(int place, EffectGoal goal);

/// The same for Insert. A Delay and a Reverb cannot do that yet.
Status checkInsert(const Song& song, int place);
/// What went into the effect goes to Master.
Command putOnInsert(int place);

/// For a command that takes the effect away from this place.
void forgetGoalsOf(Song& song, int place);

} // namespace iconsequence
