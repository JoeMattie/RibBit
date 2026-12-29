#pragma once

#include "core/edit/Command.h"
#include "core/edit/Editor.h"
#include "core/model/Pattern.h"
#include "core/playback/PlayOrder.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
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
/// spec. Old notes stay, except where a new one lands exactly on one, and except while it wipes.
///
/// It knows nothing of time or sound. Whoever uses it tells each visit when it begins, and says for which visit a key
/// counts: the one that is heard or the next one, whichever starts nearest to it. That may have begun a while ago,
/// because the ears are later than the engine. A note or stop for a visit that has not begun waits for it, wherever the
/// song goes meanwhile.
///
/// While the song plays backwards, a key that goes up writes no stop. It would stand before its note when the song
/// plays forwards, and cut off another one.
class Take {
public:
    /// Makes one edit of the song. Returns false when it cannot be made.
    using Write = std::function<bool(const Command&)>;

    /// Says how the song goes on after a pattern.
    using Options = std::function<PlayOptions()>;

    Take(const Editor&, Write, Options);

    /// The next visit begins. Does nothing when it is told again.
    void reach(const StepVisit&);

    /// A key goes down. Returns false when its note is not to be written, and then the take forgets the key. Otherwise
    /// it takes over from the key that is held on this track, which gets no stop.
    bool press(int track, const Note&, std::uint32_t visit);

    /// The key of this track goes up. Returns the visit with which its note ends, as far as that is clear by now. That
    /// is at least one after the visit of the note.
    std::uint32_t release(int track, std::uint32_t visit);

    /// The song goes on somewhere else than it would have.
    void jump();

    /// From now on, the song goes this way. Forwards at first. A stop that waits is written where the song would have
    /// gone next, and a key that is held gets none.
    void turn(PlayDirection);

    /// While this is on, every old note and stop is deleted that the playhead reaches on the tracks of wipeOn(). Off at
    /// first.
    void setWiping(bool);
    /// The tracks of the last note or chord, in place of those before. None at first, so nothing goes before a key.
    void wipeOn(std::vector<int> tracks);

    /// Where the song must not be heard, because it still has something old there that is about to be deleted.
    struct Silence {
        std::uint32_t visit = 0;
        std::vector<int> tracks;

        friend bool operator==(const Silence&, const Silence&) = default;
    };
    /// For the visit after this one, if the song does not jump. These tracks count as well as those of wipeOn().
    Silence silenceAfter(const StepVisit&, const std::vector<int>& moreTracks) const;

    /// Whether something still waits for a key that is up.
    bool isWaiting() const;

    /// The music has stopped, or the take must end at once. What still waits for keys that are up is written where the
    /// song would have gone next.
    void finishInSilence();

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
        std::uint32_t from;                        ///< The visit of its note.
        std::optional<StepVisit> writtenAt = {};   ///< The same, once the note is in the song.
        std::optional<std::uint32_t> endedBy = {}; ///< The first visit after that with something that ends it.
        std::optional<std::uint32_t> until = {};   ///< The visit for its stop. Empty while the key is down.
        std::vector<StepVisit> glides = {};        ///< Those that the stop has met.
        bool getsNoStop = false;                   ///< It was held while the song played backwards.
    };

    std::optional<Key>& keyOn(int track) { return keys.at(static_cast<std::size_t>(track)); }
    const StepVisit* begun(std::uint32_t visit) const;
    std::uint32_t newestVisit() const { return visits.empty() ? 0 : visits.back().number; }
    const Slot* slotAt(int track, const StepVisit&) const;
    std::optional<Place> placeOf(int track, const StepVisit&) const;
    std::optional<PlayPosition> positionOf(const StepVisit&) const;
    bool hasNote(int track, const StepVisit&) const;
    bool canTakeNote(int track, const StepVisit&) const;
    std::optional<StepVisit> newStopOf(int track, const StepVisit& note) const;
    std::optional<StepVisit> nextAfter(const StepVisit&) const;
    bool isWipedOn(int track) const;
    bool isOld(int track, const StepVisit&) const;
    void wipe(int track, const StepVisit&);
    bool writeNote(int track, const StepVisit&);
    bool write(int track, const StepVisit&, const Slot&);
    void follow(int track, const StepVisit&);
    void remember(std::vector<Place>&, int track, const StepVisit&) const;
    bool holds(const std::vector<Place>&, int track, const StepVisit&) const;

    const Editor& editor;
    Write writeToSong;
    Options options;
    std::shared_ptr<const Song> songBefore;
    std::deque<StepVisit> visits; ///< The latest ones.
    std::array<std::optional<Key>, trackCount> keys;
    std::vector<Place> newNotes, newStops; ///< Where this take has put them.
    std::vector<int> wipedTracks;
    bool isWiping = false;
    PlayDirection direction = PlayDirection::forwards;
};

} // namespace iconsequence
