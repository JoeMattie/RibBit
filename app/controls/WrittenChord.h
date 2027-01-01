#pragma once

#include "ChordTracks.h"
#include "core/edit/SlotCommands.h"

#include <map>
#include <optional>
#include <vector>

namespace iconsequence {

/// The notes that keys write on one step while they are held together, each on a track of its own. The lowest note is
/// on the cursor's track and the higher ones on the next tracks, whichever key came first. With Arp on, all of them
/// are one arp note on the cursor's track instead, and there can be any number of keys.
///
/// A key is only a press with a note here. So it does not matter whether it is on the screen.
class WrittenChord {
public:
    /// Has no note yet. `before` is what the column at this place of the song holds, and the chord can put it back.
    WrittenChord(int place, SlotPosition cursor, const SlotGrid& before, bool isArp = false);

    /// A key goes down. Returns the track to sound it on, which it keeps while the order by pitch moves its note to
    /// other tracks. A pitch that is there already is not added again, and sounds on the same track as before. Empty
    /// when the chord is full, and then nothing changes.
    /// `slidFrom` is the key that the same finger lets go of next. Its note goes, unless another key holds it too.
    /// A note does not sound on a track that a key of another pitch in `heldKeys` has. A key that has a track there
    /// stays on it.
    std::optional<int> press(Press, const Note&, Press slidFrom, const ChordTracks& heldKeys);
    /// A pad writes straight to its final track, so only its place and release need keeping.
    void addPad(Press, const Note&, int track);
    bool isPads() const { return pads; }
    /// Adds the note of a key that is up again, so it needs no track. Returns false when the chord is full.
    bool add(const Note&);
    /// Where a key would sound that may join later. Pads omit the pitch to get a separate track.
    std::optional<int> trackFor(std::optional<Pitch>, const ChordTracks& heldKeys) const;
    bool hasNote(Pitch) const;
    /// The note stays. Returns whether no key of the chord is held any more.
    bool letGo(Press);
    bool isHeldOnlyBy(Press key) const { return keys.size() == 1 && keys.contains(key); }
    bool contains(Press key) const { return keys.contains(key); }
    int size() const { return static_cast<int>(notes.size()); }
    bool isArpNote() const { return isArp; }
    /// Whether the key of every note is still down.
    bool isWholeHeld() const;

    bool isEmpty() const { return notes.empty(); }
    /// The smallest box round all of its notes. When they go round in the row, a slot that is not of the chord is in it.
    SlotRect box() const;
    /// The song still has all of these notes, but they and those beside them can have other velocities by now.
    void takeVelocitiesFrom(const Song&);
    /// Writes the whole chord in one change.
    Command command() const;

private:
    struct WrittenNote {
        Note note;
        std::optional<int> soundsOn; // Empty when its key was up before the note was written.
    };

    std::optional<int> newTrack(std::optional<Pitch>, Press slidFrom, const ChordTracks& heldKeys) const;
    bool isFull() const { return !isArp && size() == ChordTracks::count; }
    std::vector<NewSlot> slotsToWrite() const;

    bool pads = false;
    bool isArp;
    int place;
    SlotPosition cursor;
    SlotBlock before;               // On this step, the tracks that the chord can use.
    std::vector<WrittenNote> notes; // Also those whose keys are up.
    std::map<Press, Pitch> keys;    // Those that are down.
};

} // namespace iconsequence
