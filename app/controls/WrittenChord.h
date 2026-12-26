#pragma once

#include "ChordTracks.h"
#include "core/edit/SlotCommands.h"

#include <map>
#include <optional>
#include <vector>

namespace iconsequence {

/// The notes that keys write on one step while they are held together, each on a track of its own. The lowest note is on
/// the cursor's track and the higher ones on the next tracks, whichever key came first.
///
/// A key is only a press with a note here. So it does not matter whether it is on the screen.
class WrittenChord {
public:
    /// Has no note yet. `before` is what the column at this place of the song holds, and the chord can put it back.
    WrittenChord(int place, SlotPosition cursor, const SlotGrid& before);

    /// A key goes down. Returns the track to sound it on, which it keeps while the order by pitch moves its note to
    /// other tracks. A pitch that is there already is not added again, and sounds on the same track as before. Empty
    /// when the chord is full, and then nothing changes.
    /// `slidFrom` is the key that the same finger lets go of next. Its note goes, unless another key holds it too.
    /// A note does not sound on a track that another held key in `heldKeys` has.
    std::optional<int> press(Press, const Note&, Press slidFrom, const ChordTracks& heldKeys);
    bool hasNote(Pitch) const;
    /// Gives the place of one key to another without changing any note, as when a key cannot write its new note.
    bool handOver(Press from, Press to);
    /// Adds a key that has no note, such as one whose number has no instrument. It counts until it goes.
    void holdWithoutNote(Press);
    /// The note stays. Returns whether no other key of the chord is held.
    bool letGo(Press);
    bool isHeldOnlyBy(Press key) const { return keys.size() == 1 && keys.contains(key); }

    bool isEmpty() const { return notes.empty(); }
    /// Writes the whole chord in one change.
    Command command() const;

private:
    struct WrittenNote {
        Note note;
        int soundsOn;
    };

    std::optional<int> freeTrack(Press slidFrom, const ChordTracks& heldKeys) const;

    int place;
    SlotPosition cursor;
    SlotBlock before;               // On this step, the tracks that the chord can use.
    std::vector<WrittenNote> notes; // Also those whose keys are up.
    std::map<Press, std::optional<Pitch>> keys; // Those that are down, empty when a key has no note.
};

} // namespace iconsequence
