// STUB: live recording is paused. This part, which writes into the grid, follows the new rules, but it has not
// been built or tested yet. The part in synth/engine that knows about time and sound is still missing.
#pragma once

#include "core/edit/Editor.h"
#include "core/model/Pattern.h"
#include "core/playback/PlayOrder.h"

#include <array>
#include <compare>
#include <map>
#include <memory>
#include <optional>

namespace iconsequence {

/// What live recording does to old notes on the row when the playhead reaches them.
enum class OldNotes { keep, wipe };

struct RecordOptions {
    OldNotes oldNotes = OldNotes::keep;
};

/// One take of live recording: writes what is played into the song, as one undo step.
///
/// It follows the rules under "Live recording" in the feature spec that say what ends up in the grid.
/// It knows nothing of time or sound. Whoever uses it reports what happens in the order in which it is
/// heard: each step the playhead reaches, the middle of that step, and the keys.
class Take {
public:
    explicit Take(Editor& songEditor, RecordOptions recordOptions = {});
    ~Take();
    Take(const Take&) = delete;
    Take& operator=(const Take&) = delete;

    /// How the playhead came to a step.
    enum class Arrival {
        inOrder,       ///< Also at a change of pattern, and after a jump to step 1.
        jumpIntoMiddle ///< A jump to any other step that does not follow the one before it.
    };

    /// The playhead comes to a step. An Error says why a note that waited for it was not written.
    Status reach(const PlayPosition& step, Arrival arrival = Arrival::inOrder);

    /// The step is half over.
    void passMiddle();

    /// The step start that is nearest to a key press.
    enum class NearestStep { current, next };

    /// A key goes down, and any other key that is held counts as let go. Call letGo() for that one first,
    /// to hear what happens to its sound. A note for the next step waits
    /// until that step really starts, because only then is it certain which one it is.
    /// An Error says why the note is not recorded, such as a missing instrument.
    Status press(int track, const Note& note, NearestStep nearest);

    /// What happens to the sound of a key when it goes up.
    enum class SoundGoesOn {
        no,
        withGrid ///< Until an empty slot comes, like any note of the song.
    };

    /// The key goes up.
    SoundGoesOn letGo();

    /// The track of the key that is down. Empty when the song has taken the track over, too.
    std::optional<int> heldTrack() const;

    /// Whether a note on this track waits for the next step. The song must not play its own slot there.
    bool isWaiting(int track) const { return waiting.at(track).has_value(); }
    bool isWaiting() const;

    /// Lets go of the key and ends the wiping. After the music has stopped, writes what still waits, on
    /// the step that would have come next. Otherwise, keep reporting steps until nothing waits.
    void close();
    Status closeAfterStop(const std::optional<PlayPosition>& wouldComeNext);

    /// These say whether songToHear() has changed.
    bool setOptions(RecordOptions newOptions);
    bool chooseTrackToWipe(int track); ///< press() does it too.

    /// The song without the old notes that are about to be wiped, because those must not sound.
    std::shared_ptr<const Song> songToHear() const;

private:
    /// A slot of the song, wherever its pattern plays.
    struct Place {
        PatternId pattern;
        int track;
        int step;

        friend auto operator<=>(const Place&, const Place&) = default;
    };

    struct Key {
        int track;
        bool isInGrid = false;    ///< Its note is written.
        bool isOnItsNote = false; ///< The playhead is still on that note.
    };

    Place placeOn(int track) const { return {current.pattern, track, current.step}; }
    const Slot& slotAt(const Place& place) const;
    void wipe();
    Status writeWaiting(int track);
    Status write(const Place& place, const Slot& slot);
    bool isOld(const Place& place) const;
    bool isToBeWiped(const Place& place) const;

    Editor& editor;
    RecordOptions options;
    std::shared_ptr<const Song> songBefore;
    std::map<Place, Slot> written; ///< What this take put there last.
    PlayPosition current;
    std::array<std::optional<Note>, trackCount> waiting;
    std::optional<Key> key;         ///< The one that is down.
    std::optional<int> trackToWipe; ///< The one of the last key that was pressed.
};

} // namespace iconsequence
