#pragma once

#include "core/edit/Command.h"
#include "core/model/EffectGoals.h"

namespace iconsequence {

// Where a Delay or a Reverb of FX 1 to 8 goes. Places count from 0. Other effects always go to Master.

/// Whether setEffectGoal() can do it, and why not. An effect can go to Master, to four tracks and into every other one
/// that isOnSend(), but never in a circle.
Status checkEffectGoal(const Song& song, int place, const EffectGoal& goal);

/// A preset leaves it alone, and moveEffect() takes it along. It becomes ToMaster by itself, in the same step, when
/// the effect or its goal leaves FX 1 to 8 or becomes another kind.
Command setEffectGoal(int place, EffectGoal goal);

/// For a command that takes the effect away from this place: it goes to Master, and so does what went into it.
void forgetGoalsOf(Song& song, int place);

} // namespace iconsequence
