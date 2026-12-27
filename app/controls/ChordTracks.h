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
    /// The first of the tracks that share the keys with this one.
    static constexpr int firstBeside(int track) { return track - track % count; }
    /// So many tracks further on. After the last of the tracks that share the keys comes the first.
    static constexpr int after(int track, int howMany) { return firstBeside(track) + (track + howMany) % count; }

    /// Where a new key sounds: on the cursor's track, or else on the next one that no other key holds. A finger that
    /// slides here from another key stays on its track. Empty when other keys hold all of them.
    std::optional<int> trackFor(int cursorTrack, Press slidFrom) const;

    void hold(Press, int track);
    void letGo(Press);
    /// The track on which a key sounds, or empty when it has none.
    std::optional<int> trackOf(Press) const;
    /// Whether a key other than this one holds this track.
    bool holds(int track, Press except = Press::none) const;

private:
    std::map<Press, int> tracks;
};

} // namespace iconsequence
