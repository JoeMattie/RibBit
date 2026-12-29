#pragma once

#include "PointScreen.h"
#include "../HeardRound.h"

namespace iconsequence::mixer {

// What a pumper does to the sound, on the screen of its pedal. One round is 48 points wide, with a piece of the rounds
// beside it. The two marks at the top are where the sound is down while Shift is 0, so with Sync they are the beat.
//
// The bright line is how much goes through. The bars are the sound that goes in: what is heard of it, and fainter what
// the pumping takes away. Both go by the settings as they are now, also for sound from before. A box rides on the line
// where the song is.
PointScreen::Points pumpView(const Pumper&, const HeardRound::Picture&);

} // namespace iconsequence::mixer
