#pragma once

#include "RaisedKey.h"

#include <string>
#include <vector>

namespace iconsequence::grid {

// The pitches of a chord in semitones from the one in the name, in the order in which they play.
std::vector<int> pitchesOf(const ArpPitches&);

// What stands under the name of a note with a chord of its own: a dash for each pitch, and a dot for each semitone
// between them. It begins after the pitch in the name, so major is "...-..-". When a pitch lies below that one, it
// begins with the lowest. Nothing for a single pitch. The order in which the pitches play does not show.
std::string marksOf(const ArpPitches&);

// Draws the marks as one tiny line at the lower edge of the face, on a dark strip. They are on whole pixels of the
// screen, because they are too small to be read otherwise, and as large as there is room. When there is none for the
// dots, those run together to a thin line.
void drawChordLine(juce::Graphics&, const RaisedKey&, const std::string& marks, const Pixels&);

} // namespace iconsequence::grid
