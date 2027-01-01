#pragma once

#include "core/playback/MusicClock.h"
#include "core/playback/NoteEvent.h"
#include "core/playback/PlaceInPattern.h"
#include "core/playback/PlaceMemory.h"
#include "core/playback/PlayOrder.h"
#include "core/playback/StepAhead.h"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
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
/// Instrument Track Lock Mode, Song::trackLock, can be switched while a column plays. Undo and Redo of a switch count
/// as one. The switch writes other instruments into the notes, and it can give a row another pattern: a copy of its own
/// when the mode goes off, and the shared pattern again with Undo. From the next column on, everything plays as the
/// song has it. Until then there are three rules:
/// 1. The notes keep their instruments. A new note plays by the mode that the column began with.
/// 2. A row goes on with the pattern that the switch gave it, so edits are heard in it as before. Only a row whose
///    pattern did not stand in its slot of the song any more plays that one to the end. In rare orders of edits, such
///    as a pattern that is put into a second row before the mode goes off, a row can join in early or miss an edit.
/// 3. When the column ends, every held note ends, on all tracks. The pattern that would have stopped it may be gone.
///    A new play() is not such an end. What it does to held notes is up to its RingingNotes, as always.
///
/// It can also go backwards, through the steps and the columns. The grid is mirrored then: a note begins when the
/// playhead comes to the right edge of its step, and sounds until the next note or stop on its track that the playhead
/// comes to. Each step lasts as long as it does forwards.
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
    ///
    /// A song that takes the place of another one in the middle of a beat keeps that beat: `ticksLate` says how late
    /// the step comes by the shuffle of the other song. This step is shorter by that, and from the next one on the
    /// shuffle of this song counts. Without it, that counts at once.
    void play(const PlayPosition& from, RingingNotes ringing = RingingNotes::letGo, std::optional<int> ticksLate = {});

    /// While playing, lets the step that plays now end and goes on from this one, in time. If by then the
    /// step is on or after a pattern break, or its place is gone, playback goes on in order.
    /// See takeRefusedJump(). While stopped, it does nothing. A second jump before the step ends replaces
    /// the first.
    void jumpTo(const PlayPosition& to);

    /// The same for a whole column: goes on in this place of the playing order, with the step after the
    /// one that plays now. If that step cannot play, it goes to the beginning of the next place that can,
    /// looking from this one on.
    void jumpToPlace(int place);

    /// Lets go of every track at the beginning of the next block.
    void stop();

    void setOptions(const PlayOptions& newOptions);

    /// At half speed every step lasts twice as long, from the next block on, also what is left of the step that plays.
    /// The song keeps its tempo. Off at first.
    void setHalfSpeed(bool isOn) { clock.setHalfSpeed(isOn); }

    /// From the next block on. The playhead turns around where it is, and the step that plays does not start again.
    /// Forwards at first.
    void setDirection(PlayDirection wanted);
    PlayDirection direction() const { return heading; }

    /// The step that plays begins again with the next block, like one that something has jumped to.
    void beginStepAgain();

    /// How long a step of this song is now, in frames with their fraction. The shuffle does not count.
    double stepLength(const Song& song) const;

    // What somebody plays on a track in live recording. A visit is one time that the playhead comes to a step, counted
    // as in stepsStarted(). Nothing happens when that one has begun already. play() and stop() end both.

    /// On this visit, the song leaves the track alone, as if its slot was empty. It is the one that somebody just
    /// plays, or what it holds is about to be deleted.
    void leaveOut(int track, std::uint32_t visit);
    /// Lets go of the track when this visit begins, unless the song has something of its own there or before that. When
    /// that is a glide note there, the sound goes on in it, and is let go one step later.
    void letGoAt(int track, std::uint32_t visit);
    /// Takes back the last letGoAt() of this track.
    void keepHolding(int track);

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

    /// Whether the step that plays now, or that played last, does not simply follow the one before it: after play(), after
    /// a jump, and when the whole song starts over. When the loop goes back to its start, that follows.
    bool startedAnew() const { return isNewStart; }

    /// The pattern that plays in this row, or that played last. Null when this song does not have it.
    const Pattern* playingPattern(int row, const Song& song) const;

    /// While playing, the frames from now to the end of the step, if the tempo and the shuffle stay as they
    /// are in this song. Call it with the song of the last render() or carryOutRequests().
    std::int64_t framesLeftInStep(const Song& song) const;

    /// What another song has to play to take over at the end of the step that plays now.
    struct NextStep {
        /// The one after it, or where a jump that waits goes. At the end of the column, step 1, or backwards step 32.
        int step = 0;
        int ticksLate = 0; ///< See play().
    };
    NextStep nextStep(const Song& song) const;

    /// The step after the one that plays now, if nobody edits the song or asks for something else until then.
    struct StepAfter {
        PlayPosition position;
        bool isInSameColumn = false; ///< Then the patterns that play now go on. Or else those of the order begin.
        bool startsAnew = false;     ///< What startedAnew() will say.
        bool beginsColumn = false;   ///< Because the column before is over, or because a jump found no such step there.
    };
    /// Only while playing. Empty when nothing comes any more.
    std::optional<StepAfter> stepAfter(const Song& song) const;

    /// The steps that come after the one that plays now, one after the other, as many as `room` has place for. Fewer
    /// when the song ends, and none while it stands still. Their frames count from so many frames ago.
    std::span<const StepAhead> stepsAhead(const Song& song, int framesAgo, std::span<StepAhead> room) const;

    /// While playing, where in the column the playhead was so many frames ago, in ticks from its left edge. The step
    /// that plays now must have begun by then. It is never before the beginning of that step, which is moved to a whole
    /// sample.
    double ticksInColumn(const Song& song, int framesAgo) const;

    /// The same as something that counts on by itself, and with what comes next. `starts` are those of
    /// startsOfPatterns(), for what has to know where the patterns are in the whole song.
    PlaceInPattern placeSince(const Song& song, int framesAgo, std::span<const PatternStart> starts = {}) const;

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
        std::optional<int> ticksLate;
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

    /// Visits that are still to come.
    struct PlayedByHand {
        std::optional<std::uint32_t> leftOut;
        std::optional<std::uint32_t> letsGo;
    };

    struct PlayingPattern {
        PatternId id;
        Identity identity;
        bool beganEmpty;
    };

    void followEdits(const Song& song);
    void noteJump(const Song& song);
    std::optional<Jump> newestJump(const Song& song) const; ///< Also one that was asked for since the last block.
    void followSwitch(const Song& song);
    void followPatterns(const Song& song);
    void followPattern(int row, const Song& song);
    bool wasUndone(int row, const Song& song) const;
    void startPattern(int row, const Song& song);
    const Pattern* patternInOrder(int row, const Song& song) const;
    bool playsInOldRow(int row, const Song& song) const;
    void showPosition();
    void begin(const Song& song, std::vector<NoteEvent>& events);
    void startClock(std::int64_t tickInColumn);
    void moveOn(const Song& song, int frame, std::vector<NoteEvent>& events);
    bool goToNextStep(const Song& song);
    static bool canHappen(const Jump& jump, const Song& song);
    bool goTo(const std::optional<PlayPosition>& position, const Song& song);
    int placeAfterThis() const;
    std::optional<PlayPosition> afterColumnEnd(const Song& song) const;
    bool startsOver(const PlayPosition& next) const;
    void playStep(const Song& song, int frame, std::vector<NoteEvent>& events);
    void playDelayed(const Song& song, int frames, std::vector<NoteEvent>& events);
    int stepOfSound(int track) const;
    InstrumentNumber instrumentInColumn(const Song& song, SlotPosition at) const;
    void end(PlayState reason, int frame, std::vector<NoteEvent>& events);

    double sampleRate;
    PlayOptions options;
    PlayDirection heading = PlayDirection::forwards;
    bool groupIsNew = false;
    PlayState playState = PlayState::stopped;
    PlayPosition current;
    std::uint32_t startedSteps = 0;
    std::uint32_t startedStretches = 0; ///< See PlaceInPattern.
    bool isNewStart = false;

    // The patterns that play and what they hold, as it was when the song last had them, and their place in the order.
    std::array<std::optional<PlayingPattern>, rowCount> playingPatterns;
    SlotGrid playingSlots;
    std::optional<FollowedPlace> playingPlace; ///< Empty before the first one.
    PlaceMemory places;

    // For switches of Track Lock while a column plays.
    std::optional<Identity> followedSwitch; ///< Song::trackLockSwitch in the last block.
    std::bitset<rowCount> rowsInPlace;      ///< The rows whose pattern stood in its slot of the song in the last block.
    bool playsByTracks = false;             ///< Whether the mode was on when the column began.
    bool wasSwitched = false;               ///< Whether the mode was switched since then.
    SlotGrid heardSlots;                    ///< If so, what the patterns held before.
    bool endsHeldNotes = false;             ///< Whether the next step begins the column after that one.

    std::optional<StartRequest> startRequest;
    std::optional<JumpRequest> jumpRequest;
    std::optional<Jump> waitingJump;
    std::array<PlayedByHand, trackCount> playedByHand;
    /// Where the last note is a glide note. Backwards it comes before the note that it glides from, so that one glides.
    std::bitset<trackCount> lastIsGlide;
    std::bitset<trackCount> delayed;
    std::bitset<trackCount> delayedGlides;
    bool restartRequested = false;
    bool releaseRequested = false;
    bool jumpWasRefused = false;

    MusicClock clock;
    std::int64_t columnStartTick = 0; ///< Where the left edge of the column is.
};

} // namespace iconsequence
