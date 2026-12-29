#pragma once

#include "core/model/Song.h"

namespace iconsequence::look {

// The numbers on screen of the four tracks that a row of patterns plays, such as "5-8". Rows count from 0.
juce::String tracksInRow(int row);

// The words that go with drawSilentSign(): why MUTE or SOLO silences this track, or nothing while it can be heard.
juce::String whySilent(const Song&, int track);

// The same about all tracks together, for a screen reader. Nothing while they can all be heard.
juce::String describeSilentTracks(const Song&);

} // namespace iconsequence::look
