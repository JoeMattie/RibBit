#pragma once

#include "core/edit/Command.h"
#include "core/edit/Editor.h"
#include "core/model/Pattern.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <vector>

namespace iconsequence {

/// One time that the playhead comes to a step. When a pattern comes round again, its steps have new visits.
struct StepVisit {
    std::uint32_t number = 0;       ///< Counts the visits one by one, whichever step they are to.
    std::optional<Identity> column; ///< Empty when the song does not have it any more.
    int step = 0;
};

/// One take of live recording: writes what is played into the song, by the rules under "Live recording" in the feature
/// spec. Old notes stay, except where a new one lands exactly on one.
///
/// It knows nothing of time or sound. Whoever uses it tells each visit when it begins, and says for which visit a key
/// counts: the one that is heard or the next one, whichever starts nearest to it. That may have begun a while ago,
/// because the ears are later than the engine. A note or stop for a visit that has not begun waits for it.
///
/// It takes one key at a time. While that is held, a key on another track is not written. Two more cases of the spec
/// are not built yet, and write nothing: a note on top of one from the same take, unless the key of that one is held or
/// its stop waits, and a stop for a note that has met a glide.
class Take {
public:
    /// Makes one edit of the song. Returns false when it cannot be made.
    using Write = std::function<bool(const Command&)>;

    Take(const Editor&, Write);

    /// The next visit begins. Does nothing when it is told again.
    void reach(const StepVisit&);

    /// A key goes down. Returns false when its note is not to be written, and then the take forgets the key. Otherwise
    /// it takes over from the key that is held on this track, which gets no stop.
    bool press(int track, const Note&, std::uint32_t visit);

    /// The key goes up whose press() was the last to return true. Returns the visit with which its note ends, which is
    /// at least one after that of the note.
    std::uint32_t release(std::uint32_t visit);

    /// Writes nothing more for the keys so far, neither notes and stops that wait nor a stop when a key goes up.
    void dropKeys();

private:
    /// A slot of the song, wherever its pattern plays.
    struct Place {
        Identity pattern;
        SlotPosition slot;

        friend bool operator==(const Place&, const Place&) = default;
    };

    /// A key that is down, or that is up while its note or stop still waits.
    struct Key {
        Note note;
        std::uint32_t from; ///< The visit of its note.
        std::optional<Place> written = {};         ///< Its note. Empty while that waits.
        std::optional<std::uint32_t> endedBy = {}; ///< The first visit after that with something in its slot.
        std::optional<std::uint32_t> until = {};   ///< The visit for its stop. Empty while the key is down.
    };

    std::optional<Key>* keyDown();
    const StepVisit* begun(std::uint32_t visit) const;
    std::uint32_t newestVisit() const { return visits.empty() ? 0 : visits.back().number; }
    const Slot* slotAt(int track, const StepVisit&) const;
    std::optional<Place> placeOf(int track, const StepVisit&) const;
    bool isEmpty(int track, const StepVisit&) const;
    bool canTakeNote(int track, const StepVisit&) const;
    bool writeNote(int track, const StepVisit&);
    bool write(int track, const StepVisit&, const Slot&);
    void follow(int track, const StepVisit&);

    const Editor& editor;
    Write writeToSong;
    std::deque<StepVisit> visits; ///< The latest ones.
    std::array<std::optional<Key>, trackCount> keys;
    std::vector<Place> newNotes; ///< Where this take has put one.
};

} // namespace iconsequence
