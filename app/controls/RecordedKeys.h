#pragma once

#include "ChordTracks.h"
#include "HeardSteps.h"
#include "WaitingKeys.h"

#include <cstdint>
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
        NoteOffset offset;
        bool beginsNote;                      ///< It is the first, or counts for another visit than the key before.
        std::optional<int> track = {};        ///< Where its note is written. Empty while the key waits.
        std::optional<std::uint32_t> up = {}; ///< The visit at which it was let go.
        std::optional<Press> lastRival = {};  ///< While it is up without a stop: the newest key by then.
        bool isLeaving = false;               ///< A new key can have its track.
    };
    struct Placed {
        WaitingKeys::Key key;
        std::optional<int> track; ///< Empty when all tracks are taken.
    };

    bool isEmpty() const { return keys.empty(); }
    /// Whether a key is down that a new one can join.
    bool isAnyHeld() const;
    /// Whether one of those has its track already.
    bool isAnyPlacedHeld() const;
    /// The track of the cursor when the first of those keys came.
    int firstTrack() const { return cursorTrack; }
    bool hasNoteOn(int track, std::uint32_t visit) const;
    /// Null for every press that is not here.
    const Key* find(Press) const;
    std::vector<Press> allDown() const;
    RecordedStart newestStart() const { return {keys.back().visit, keys.back().offset}; }
    /// Those that have no track for their note yet.
    std::vector<Key> waiting() const;

    void add(Press, Pitch, RecordedStart, int trackOfCursor);
    /// Gives each of these keys a track for its note. Those that count for the same step lie by pitch. A key whose
    /// track one of them gets is not here any more, because the new note ends its own.
    std::vector<Placed> place(WaitingKeys::Keys);
    /// A new note takes over this track from its previous press.
    void placeOnTrack(Press, int track);
    /// For keys that are written as one note, so that each of them has the same track.
    void placeTogether(Press, int track);
    /// Where the notes of a chord are written: of these keys, and of the older ones that are still held.
    std::vector<int> tracksOfChord(const std::vector<Placed>& newest) const;
    void letGo(Press, std::uint32_t visit);
    /// Those that are up and need a stop, each of them once. As long as a key that came before one went up has no
    /// track, it can take that of this one, and then no stop belongs between them.
    std::vector<Key> takeEnded();
    void forget(Press);
    /// This key is about to go up, and a new one can have its track.
    void leave(Press);
    void clear() { keys.clear(); }

private:
    std::optional<int> trackFor(const Key&) const;

    std::vector<Key> keys; ///< Those that are down, and those that are up while others of their chord are held.
    int cursorTrack = 0;
};

} // namespace iconsequence
