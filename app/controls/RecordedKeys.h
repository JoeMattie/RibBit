#pragma once

#include "ChordTracks.h"
#include "WaitingKeys.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace iconsequence {

/// The keys of a live recording. Each one held has a track of its own in the song, from that of the cursor on. That
/// is clear only once it is known whether a key belongs to a chord or is the next note of a melody. By then it sounds
/// already, so it can sound on another track than the one where it is written. With Arp on, all are on one track.
class RecordedKeys {
public:
    struct Key {
        Press press;
        Pitch pitch;
        std::uint32_t visit;                  ///< The one for which its note counts.
        bool beginsChord;                     ///< None of the others was held when it came.
        bool beginsNote;                      ///< The same, or it counts for another visit than the key before.
        std::optional<int> track = {};        ///< Where its note is written. Empty while the key waits.
        std::optional<std::uint32_t> up = {}; ///< The visit at which it was let go.
        bool isLeaving = false;               ///< Others have begun the next note or chord since.
    };
    struct Placed {
        WaitingKeys::Key key;
        std::optional<int> track; ///< Empty when all tracks are taken.
    };

    bool isEmpty() const { return keys.empty(); }
    /// Whether a key is down that a new one can join.
    bool isAnyHeld() const;
    /// The track of the cursor when the first of those keys came.
    int firstTrack() const { return cursorTrack; }
    /// Null for every press that is not here.
    const Key* find(Press) const;
    std::vector<Press> allDown() const;
    std::uint32_t visitOfNewest() const { return keys.back().visit; }

    void add(Press, Pitch, std::uint32_t visit, int trackOfCursor);
    /// Gives each of these keys a track for its note. Those that count for the same step lie by pitch. A key whose
    /// track one of them gets is not here any more, because the new note ends its own.
    std::vector<Placed> place(WaitingKeys::Keys);
    /// For keys that are written as one note, so that each of them has the same track.
    void placeTogether(Press, int track);
    void letGo(Press, std::uint32_t visit);
    void forget(Press);
    /// All keys but these are about to go up, and new ones can have their tracks.
    void othersLeave(const std::function<bool(Press)>& stays);
    void clear() { keys.clear(); }

private:
    std::optional<int> trackFor(const Key&) const;

    std::vector<Key> keys; ///< Those that are down, and those that are up while others of their chord are held.
    int cursorTrack = 0;
};

} // namespace iconsequence
