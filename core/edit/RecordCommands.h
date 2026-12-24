#pragma once

#include "core/edit/Editor.h"
#include "core/playback/PlayOrder.h"

#include <compare>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace iconsequence {

/// One thing that happened while recording.
struct RecordedSlot {
    /// What happened:
    ///   - A Note: a key went down on this track.
    ///   - A Stop: the key that is held on this track went up. Leave it out for a key that was still down
    ///     when another one on its track took over.
    ///   - Empty: the playhead reached this step. The track does not matter.
    Slot slot;
    int track = 0;

    /// For a key, the step whose start was nearest in time: the one playing then, or the one that plays
    /// next. A stop never goes in the note's own step. When a key goes up that early, Take looks from the
    /// step that normally follows. Only if a jump is waiting, pass the step it leads to instead.
    PlayPosition step;

    /// Goes up by one with every step that plays, so that the passes of a loop can be told apart.
    std::int64_t visit = 0;
};

/// What live recording does to old notes on the row when the playhead reaches them.
enum class OldNotes { keep, wipe };

struct RecordOptions {
    OldNotes oldNotes = OldNotes::keep;
};

/// One take of live recording. Make it when playing and recording are both on, and destroy it as soon
/// as either is switched off. Everything that changes in the song meanwhile is one undo step.
///
/// It writes what was played into the song, by the rules under "Live recording" in the feature spec.
/// What you hear meanwhile is up to the player.
class Take {
public:
    explicit Take(Editor& songEditor, RecordOptions recordOptions = {});
    ~Take();
    Take(const Take&) = delete;
    Take& operator=(const Take&) = delete;

    /// Writes what happened since the last call. Pass it in the order in which it was heard, and pass a
    /// key that goes up at the end of the take before you destroy it. `playing` is how the song plays now.
    ///
    /// An Error says why a note was not written, such as a missing instrument. The rest still is.
    Status add(const std::vector<RecordedSlot>& recorded, PlayOptions playing);

    /// For the toggle, which works at once.
    void setOptions(RecordOptions newOptions) { options = newOptions; }

private:
    /// A slot of the song, wherever its pattern plays.
    struct Place {
        PatternId pattern;
        int track;
        int step;

        friend auto operator<=>(const Place&, const Place&) = default;
    };

    /// The note whose key is down. Forgotten once something else has ended it.
    struct HeldNote {
        PlayPosition step;
        int track;
        std::int64_t visit;
    };

    static Place placeOf(const PlayPosition& step, int track) { return {step.pattern, track, step.step}; }
    static const Slot& slotAt(const Song& song, const Place& place);
    template <typename IsWanted>
    static std::optional<Place> findAhead(
        const Song& song, int track, std::optional<PlayPosition> from, PlayOptions playing, IsWanted isWanted);

    void reach(const RecordedSlot& step);
    Status press(const RecordedSlot& key, Note note, PlayOptions playing);
    void letGo(const RecordedSlot& nearest, PlayOptions playing);
    Status write(const Place& place, const Slot& slot);

    std::optional<Place> stopNeededOnlyBy(const RecordedSlot& note, PlayOptions playing) const;
    bool endsForOthers(const Place& stop, const RecordedSlot& note, PlayOptions playing) const;
    bool isOld(const Place& place) const;
    bool canBeWiped(const Place& place) const;

    Editor& editor;
    RecordOptions options;
    std::shared_ptr<const Song> songBefore;
    std::map<Place, Slot> written;
    std::optional<HeldNote> held;
    std::optional<int> trackToWipe; ///< The one of the last key that was pressed.
};

} // namespace iconsequence
