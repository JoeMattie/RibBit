#pragma once

#include "core/model/Song.h"

namespace iconsequence::test {

// What the tracks of a whole column hold.

// Something of everything: many notes, soft and loud, glides, stops, several instruments and an early end.
SlotGrid busyPattern();

// A note in each of the 384 slots: scales over all octaves, repeated notes, and each instrument colour.
SlotGrid fullPattern();

// Notes of every length up to 15 steps, each with its stop, on all tracks. One stop has no note, one note no stop, and
// the last steps are after the end.
SlotGrid patternWithManyStops();

// A note on every second step of all tracks, which is as many tails as fit.
SlotGrid patternWithManyTails();

// The same, but every note has a chord of its own, with two to five pitches.
SlotGrid withChords(SlotGrid);

// The new song with all built-in sounds: some fade at once, some slowly, and some never.
Song songWithEverySound();

// Writes these slots into the four patterns of a column.
void fillColumn(Song&, int place, const SlotGrid&);

// Four new empty patterns that play after everything else. Returns their place.
int appendColumn(Song&);

} // namespace iconsequence::test
