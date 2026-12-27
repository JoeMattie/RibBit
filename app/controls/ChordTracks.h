#pragma once

#include "HeldNotes.h"

#include <functional>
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
    /// The same from any track on, and without those that are reserved.
    std::optional<int> firstFree(int from, Press slidFrom, const std::function<bool(int track)>& isReserved) const;

    void hold(Press, int track);
    /// Returns whether this key held a track and was not leaving.
    bool letGo(Press);
    /// All keys but these belong to a chord that is over, and are about to go up. Until then they keep their tracks,
    /// but a new key takes one of them rather than none.
    void othersLeave(const std::function<bool(Press)>& stays);

    bool isEmpty() const { return tracks.empty(); }
    /// The track on which a key sounds, or empty when it has none.
    std::optional<int> trackOf(Press) const;

private:
    struct HeldTrack {
        int track;
        bool isLeaving = false;
    };
    std::map<Press, HeldTrack> tracks;
};

} // namespace iconsequence
