#pragma once

#include "HeldNotes.h"

#include <map>
#include <optional>
#include <vector>

namespace iconsequence {

/// One arp note for keys that are held together: at the lowest of them, with the distances to the five lowest ones as
/// its chord. One key alone gives a plain note. `note` says the rest, such as the velocity.
Note noteOfKeys(Note, std::vector<Pitch> keys);

/// Keys that are held together while Arp is on. They sound as one note on one track, which runs through all of them. A
/// key that goes up stays in the chord until the last one is up.
class ArpKeys {
public:
    /// The first key begins the note that is heard, with its pitch and its velocity.
    void add(Press, const Note&, bool isDown);
    /// For a key that does not belong to these any more. Its pitch goes, unless another key holds it too.
    void takeOut(Press);
    void letGo(Press);

    /// The note with which they began to sound. It can also be that of a key which is not among them.
    const Note& firstNote() const { return first; }
    void goOnFrom(const Note& note) { first = note; }

    bool isEmpty() const { return keys.empty(); }
    bool contains(Press press) const { return keys.contains(press); }
    bool isHeld() const { return !presses().empty(); }
    std::vector<Press> presses() const; ///< Of the keys that are down.
    std::vector<Pitch> pitches() const; ///< Of all keys, from the lowest on, each once.

    /// As it is heard. The pitch stays that of the first note.
    Note sounding() const;

private:
    struct Key {
        Pitch pitch;
        bool isDown;
    };

    Note first;
    std::map<Press, Key> keys;
};

} // namespace iconsequence
