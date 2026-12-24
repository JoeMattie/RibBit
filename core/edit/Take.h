// STUB: live recording is on hold, because the rules for how a note ends may change. Take has no tests yet,
// treats the end of a take by an older draft of the rules, and nothing in synth/engine uses it so far.
#pragma once

#include "core/edit/Editor.h"
#include "core/playback/Visit.h"

#include <compare>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace iconsequence {

/// What live recording does to old notes on the row when the playhead reaches them.
enum class OldNotes { keep, wipe };

struct RecordOptions {
    OldNotes oldNotes = OldNotes::keep;
};

/// One take of live recording: writes what is played into the song, as one undo step.
///
/// It follows the rules under "Live recording" in the feature spec that say what ends up in the grid.
/// Those about time and sound are up to Recorder in synth/engine, which tells it what happens. The app
/// uses only Recorder.
///
/// Keys name the visit where they belong by its number. That can be the visit that comes next. The note
/// or the stop then waits for it, because only then is it certain which step it is.
class Take {
public:
    explicit Take(Editor& songEditor, RecordOptions recordOptions = {});
    ~Take();
    Take(const Take&) = delete;
    Take& operator=(const Take&) = delete;

    /// The playhead comes to a step. Report every visit, in order. `playing` is how the song plays then.
    /// An Error says why a note that waited for this visit was not written.
    Status reach(const Visit& visit, PlayOptions playing);

    /// A key goes down. It takes over from a key that is held on the same track. Let go of one on another
    /// track first. An Error says why the note is not written, such as a missing instrument.
    Status press(int track, const Note& note, std::int64_t visit);

    /// The key that is held goes up.
    void letGo(std::int64_t visit);

    /// Writes what still waits, where the song would have gone. `next` is the step that would have
    /// followed the last visit. Let go of the key first, and use the take no more after this.
    Status finish(std::optional<PlayPosition> next, PlayOptions playing);

    /// The track of the key that is down.
    std::optional<int> heldTrack() const;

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

    /// A key that was pressed, until its note is written and has ended.
    struct Key {
        int track;
        Note note;
        std::int64_t visit;                    ///< Where the note belongs.
        std::int64_t seenUntil;                ///< The last visit that was looked at for this key.
        std::optional<Place> place = {};       ///< Where the note was written.
        std::optional<std::int64_t> stopFrom = {}; ///< After the key went up: the first visit that can take its stop.
        std::optional<Place> firstGlide = {};  ///< The first slot that the stop had to pass.
        bool hasEnded = false;                 ///< Nothing is left to write.
    };

    static Place placeOf(const PlayPosition& step, int track) { return {step.pattern, track, step.step}; }
    static const Slot& slotAt(const Song& song, const Place& place);
    template <typename IsWanted>
    static std::optional<Place> findAhead(
        const Song& song, int track, std::optional<PlayPosition> from, PlayOptions playing, IsWanted isWanted);

    Status catchUp();
    Status look(Key& key, const Visit& visit);
    Status writeNote(Key& key, const PlayPosition& step);
    void lookForEnd(Key& key, const Visit& visit);
    void wipe(const Visit& visit);
    Status write(const Place& place, const Slot& slot);

    std::optional<Place> stopNeededOnlyBy(const Place& note, const PlayPosition& step) const;
    bool endsForOthers(const Place& stop, const Place& note, const PlayPosition& step) const;
    bool isOld(const Place& place) const;
    bool canBeWiped(const Place& place) const;

    Editor& editor;
    RecordOptions options;
    PlayOptions playOptions;
    std::shared_ptr<const Song> songBefore;
    std::map<Place, Slot> written;
    std::deque<Visit> visits; ///< The last ones, because a key can be reported a little late.
    std::vector<Key> keys;    ///< In the order they were pressed. Only the last one can still be down.
    std::optional<int> trackToWipe; ///< The one of the last key that was pressed.
};

} // namespace iconsequence
