#pragma once

#include "core/model/Song.h"

namespace iconsequence {

/// Before a sound had four oscillators, a control called Chord played up to three more notes with the same settings. This
/// gives such a sound an oscillator for each of these notes instead, and it sounds as before.
///
/// It leaves a sound alone when that is not possible: when Roll plays the notes in turn, when other oscillators are in
/// use, or when a setting would go over its limit. The synth still plays the old chord then.
Instrument withOscillatorsForChord(Instrument sound);

/// The same for all sounds of a song. What an automation note changes in such a sound changes in all oscillators that came
/// from the chord. An instrument whose oscillators could not follow one of them stays as it is too, and so does a noise
/// that an automation note turns into a tone, because the chord is heard from there on.
Song withOscillatorsForChords(Song song);

} // namespace iconsequence
