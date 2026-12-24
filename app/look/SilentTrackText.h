#pragma once

#include "core/model/Song.h"

namespace iconsequence::look {

// The words that go with drawSilentSign(): why MUTE or SOLO silences this track, or nothing while it can be heard.
juce::String whySilent(const std::array<TrackSettings, trackCount>&, int track);

// The same about all tracks together, for a screen reader. Nothing while they can all be heard.
juce::String describeSilentTracks(const std::array<TrackSettings, trackCount>&);

} // namespace iconsequence::look
