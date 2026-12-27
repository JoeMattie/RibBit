#pragma once

#include "core/playback/MusicClock.h"
#include "core/playback/NoteEvent.h"
#include "core/playback/PlaceMemory.h"
#include "core/playback/PlayOrder.h"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace iconsequence {

enum class PlayState {
    stopped,
    playing,
    songEnded,    ///< A song that does not repeat reached its end.
    nothingToPlay ///< Every place that could play has a break on step 1.
};

/// What play() does with notes from before that still sound.
enum class RingingNotes {
    letGo,
    leaveAlone ///< The caller ends them.
};

/// Turns a song into note events. It knows nothing of sound cards or clocks: each render() call moves
/// it on by one block, so it runs live or as fast as the computer can.
///
/// The song may be edited between blocks. Tempo, shuffle, notes and breaks take effect as they come.
/// Edits to the playing order count when the column that plays has ended. Until then its patterns play on,
/// even if they were taken out of the song. Two things count at once: a pattern that comes into an empty slot of the
/// column joins in, and one that began empty in such a slot goes when Undo takes it out of the song.
///
/// A switch of Song::trackLock changes only which instruments play, and that counts from the next column on. Undo and
/// Redo that go past a switch count as one, too. The column that plays keeps the instrument of each note as it was last
/// heard, and a new note plays by the mode that the column began with. Everything else goes on as without a switch. Two
/// things keep it so:
/// - A row whose pattern the switch splits goes on with the copy that it gets, and back with Undo.
/// - When the column ends while a switch waits, a held note that began in it ends too, unless its pattern still stands
///   in its place in the song.
///
/// After the constructor, every function is safe on the sound thread.
class Sequencer {
public:
    explicit Sequencer(double sampleRateToUse = 44100.0) : sampleRate(sampleRateToUse), clock(sampleRateToUse) {}

    /// Goes on where another sequencer is, with its options, for a change of sample rate. A step that
    /// plays starts again, and a jump that waits for its end still comes.
    void carryOnFrom(const Sequencer& old);

    // Places in these count in the song that the next block plays. From then on they are followed through
    // edits.

    /// Starts at this step at the beginning of the next block. While playing, it starts again from there.
    void play(const PlayPosition& from, RingingNotes ringing = RingingNotes::letGo);

    /// While playing, lets the step that plays now end and goes on from this one, in time. If by then the
    /// step is on or after a pattern break, or its place is gone, playback goes on in order.
    /// See takeRefusedJump(). While stopped, it does nothing. A second jump before the step ends replaces
    /// the first.
    void jumpTo(const PlayPosition& to);

    /// The same for a whole column: goes on in this place of the playing order, with the step after the
    /// one that plays now. If that step cannot play, it goes to step 1 of the next place that can,
    /// looking from this one on.
    void jumpToPlace(int place);

    /// Lets go of every track at the beginning of the next block.
    void stop();

    void setOptions(const PlayOptions& newOptions);

    /// Carries out play() and stop() now, at the beginning of the next block. render() does it too, so
    /// call this only when something else has to come after them.
    void carryOutRequests(const Song& song, std::vector<NoteEvent>& events);

    /// Moves on by one block of any size and adds its events to the end of the list, in time order.
    /// Nothing is allocated when the list has room for mostEvents().
    void render(const Song& song, int frameCount, std::vector<NoteEvent>& events);

    PlayState state() const { return playState; }

    /// The step that plays now, or that played last. The place is empty while it is not in the song.
    const PlayPosition& position() const { return current; }

    /// The column that plays now, or that played last, also when it is not in the song any more. Empty before
    /// the first one.
    std::optional<Identity> playingColumn() const;

    /// How many steps have started. It tells a step that starts again from one that goes on.
    std::uint32_t stepsStarted() const { return startedSteps; }

    /// While playing, the frames from now to the end of the step, if the tempo and the shuffle stay as they
    /// are in this song. Call it with the song of the last render() or carryOutRequests().
    std::int64_t framesLeftInStep(const Song& song) const;

    /// True while a jump waits for the step that plays now to end.
    bool isJumpWaiting() const { return waitingJump.has_value(); }

    /// True once after a jump could not happen when its time came.
    bool takeRefusedJump();

    static std::size_t mostEvents(int frameCount, double sampleRate);

    /// Two steps never start closer together than this many frames, at any tempo and shuffle.
    static double shortestStep(double sampleRate);

private:
    struct StartRequest {
        PlayPosition from;
        RingingNotes ringing;
    };

    struct JumpRequest {
        std::optional<int> place;
        std::optional<int> step; ///< Empty for the one after the step that plays when the time comes.
    };

    /// A jump that waits for the end of the step. It is followed through edits.
    struct Jump {
        FollowedPlace place;
        std::optional<int> step;
    };

    struct PlayingPattern {
        PatternId id;
        Identity identity;
        bool beganEmpty;
        std::optional<PatternSplit> split;
        bool isSetAside = false; ///< Whether the song has it in no column, so that a new pattern can take its number.
    };
    static PlayingPattern asPlaying(const Pattern& pattern)
    {
        return {pattern.id, pattern.identity, pattern.beganEmpty, pattern.split};
    }

    void followEdits(const Song& song);
    void noteJump(const Song& song);
    void followSplits(const Song& song);
    const Pattern* patternAfterSwitch(int row, const PlayingPattern& playing, const Song& song) const;
    void followPatterns(const Song& song);
    void followPattern(int row, const Song& song);
    bool wasUndone(int row, const Song& song) const;
    void startPattern(int row, const Song& song);
    void playPattern(int row, const Pattern& pattern);
    const Pattern* patternInOrder(int row, const Song& song) const;
    bool isPlayingElsewhere(int row, const Song& song) const;
    void showPosition();
    void begin(const Song& song, std::vector<NoteEvent>& events);
    void startClock(const Song& song);
    void moveOn(const Song& song, int frame, std::vector<NoteEvent>& events);
    bool goToNextStep(const Song& song);
    static bool canHappen(const Jump& jump, const Song& song);
    bool goToPlace(int place, const Song& song);
    bool goTo(const std::optional<PlayPosition>& position, const Song& song);
    void endNotesOutOfPlace(const Song& song);
    std::optional<PlayPosition> afterColumnEnd(const Song& song) const;
    void playStep(const Song& song, int frame, std::vector<NoteEvent>& events);
    InstrumentNumber instrumentInColumn(const Song& song, int track, const Note& note) const;
    bool isSwitchWaiting(const Song& song) const;
    void end(PlayState reason, int frame, std::vector<NoteEvent>& events);

    double sampleRate;
    PlayOptions options;
    bool groupIsNew = false;
    PlayState playState = PlayState::stopped;
    PlayPosition current;
    std::uint32_t startedSteps = 0;

    // The patterns that play and what they hold, as it was when the song last had them, and their place in the order.
    std::array<std::optional<PlayingPattern>, rowCount> playingPatterns;
    SlotGrid playingSlots;
    std::optional<FollowedPlace> playingPlace; ///< Empty before the first one.
    PlaceMemory places;

    std::optional<Identity> columnSwitch;   ///< The switch of the mode that the column began with.
    bool playsByTracks = false;             ///< Whether the mode was on when the column began.
    std::optional<Identity> followedSwitch; ///< The switch of the song that the patterns were last followed in.
    SlotGrid heardSlots;                    ///< What the patterns held before a switch began to wait.
    /// For each track whose note began in this column and has not ended, the pattern that the note is from. The row can
    /// play another one by now, because Undo took that one away.
    std::array<std::optional<PlayingPattern>, trackCount> heldNotes;
    std::bitset<trackCount> endingNotes; ///< The tracks whose note ends with the column that played before.

    std::optional<StartRequest> startRequest;
    std::optional<JumpRequest> jumpRequest;
    std::optional<Jump> waitingJump;
    bool restartRequested = false;
    bool releaseRequested = false;
    bool jumpWasRefused = false;

    MusicClock clock;
    std::int64_t columnStartTick = 0;
};

} // namespace iconsequence
