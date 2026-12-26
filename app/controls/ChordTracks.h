#pragma once

#include "HeldNotes.h"

#include <map>
#include <optional>

namespace iconsequence {

/// Knows which track each held key sounds on, so that the keys of a chord do not take each other's track.
class ChordTracks {
public:
    /// How many keys sound together. So many tracks side by side share the keys, which are those of one row of
    /// patterns now.
    static constexpr int count = tracksInPattern;

    /// Where a new key sounds: on the cursor's track, or else on the next one that no other key holds. After the last
    /// of the tracks that share the keys comes the first. A finger that slides here from another key stays on its
    /// track. Empty when other keys hold all of them.
    std::optional<int> trackFor(int cursorTrack, Press slidFrom) const;

    void hold(Press, int track);
    void letGo(Press);

private:
    std::map<Press, int> tracks;
};

} // namespace iconsequence
