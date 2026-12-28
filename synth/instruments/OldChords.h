#pragma once

#include "core/model/Song.h"

namespace iconsequence {

/// Before a sound had four oscillators, a control called Chord played up to three more notes with the same settings. This
/// gives such a sound an oscillator for each of these notes instead, and it sounds as before.
///
/// It leaves a sound alone when that is not possible: when Roll is on, when other oscillators are in use, when the
/// arpeggiator is set to All at once, or when a setting would go over its limit. The synth still plays the old chord then.
Instrument withOscillatorsForChord(Instrument sound);

/// The same for all sounds of a song. What an automation note changes in such a sound changes in all oscillators that came
/// from the chord. An instrument whose oscillators could not follow one of them stays as it is too, and so does a noise
/// that an automation note turns into a tone, because the chord is heard from there on.
Song withOscillatorsForChords(Song song);

/// Another old control, Roll, played the notes of the chord in turn. This gives such a sound an arpeggiator with the
/// same pitches instead, and it sounds as before.
Instrument withArpeggiatorForRoll(Instrument sound);

/// Except when this is true. Roll moved only the tone of the first oscillator, and the arpeggiator moves everything. So
/// a sub, the other oscillators and Crunch do not stay on the note any more. An automation note can bring in a sub or
/// Crunch too, so it needs the song and the number of the instrument, or 0 for a saved sound.
bool movesMoreThanRoll(const Instrument& oldSound, const Song& song, int number);

/// Both, for a sound or a song that comes from a file.
///
/// In test 54, the arpeggiator could also begin with another pitch than the note itself, or without it. Now the note
/// always comes first. So this takes the other pitch out of the sounds, the arp notes and the automation notes.
Instrument broughtUpToDate(Instrument sound);
Song broughtUpToDate(Song song);

/// Whether a sound of a song sounds a little different after that. It takes the same as movesMoreThanRoll().
bool soundsDifferentNow(const Instrument& oldSound, const Song& song, int number);

} // namespace iconsequence
