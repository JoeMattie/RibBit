#pragma once

#include "core/playback/NoteEvent.h"
#include "core/playback/PlaceMemory.h"
#include "core/playback/PlayOrder.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace iconsequence {

enum class PlayState {
    stopped,
    playing,
    songEnded,    ///< A song that does not repeat reached its end.
    nothingToPlay ///< Every pattern that could play has a break on step 1.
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
/// Edits to the playing order count when the pattern that plays has ended. Until then it plays on, even
/// if it was taken out of the song.
///
/// After the constructor, every function is safe on the sound thread.
class Sequencer {
public:
    explicit Sequencer(double sampleRateToUse = 44100.0) : sampleRate(sampleRateToUse) {}

    /// Goes on where another sequencer is, with its options, for a change of sample rate. A step that
    /// plays starts again, and a jump that waits for its end still comes.
    void carryOnFrom(const Sequencer& old);

    // Edits may shift the places before a request is carried out. So these three also take the identity
    // of the place, from the song that the caller saw. Without one, the index counts in the song that
    // the next block plays.

    /// Starts at this step at the beginning of the next block. While playing, it starts again from there.
    void play(const PlayPosition& from, std::optional<Identity> place = std::nullopt,
        RingingNotes ringing = RingingNotes::letGo);

    /// While playing, lets the step that plays now end and goes on from this one, in time. If the step is
    /// on or after a pattern break by then, playback goes on in order. See takeRefusedJump().
    /// While stopped, it does nothing. A second jump before the step ends replaces the first.
    void jumpTo(const PlayPosition& to, std::optional<Identity> place = std::nullopt);

    /// The same for a whole pattern: goes on in this place of the playing order, with the step after the
    /// one that plays now. If that step cannot play, it goes to step 1 of the next pattern that can,
    /// looking from this place on.
    void jumpToPlace(int orderIndex, std::optional<Identity> place = std::nullopt);

    /// Lets go of every track at the beginning of the next block.
    void stop();

    /// The group counts in the song that the next block plays. After that it is followed through edits.
    void setOptions(const PlayOptions& newOptions);

    /// Carries out play() and stop() now, at the beginning of the next block. render() does it too, so
    /// call this only when something else has to come after them.
    void carryOutRequests(const Song& song, std::vector<NoteEvent>& events);

    /// Moves on by one block of any size and adds its events to the end of the list, in time order.
    /// Nothing is allocated when the list has room for mostEvents().
    void render(const Song& song, int frameCount, std::vector<NoteEvent>& events);

    PlayState state() const { return playState; }

    /// The step that plays now, or that played last. orderIndex is empty while the place is not in the
    /// song, and the pattern is 0 while the pattern is not.
    const PlayPosition& position() const { return current; }

    /// True while a jump waits for the step that plays now to end.
    bool isJumpWaiting() const { return waitingJump.has_value(); }

    /// True once after a jump could not happen when its time came.
    bool takeRefusedJump();

    static std::size_t mostEvents(int frameCount, double sampleRate);

private:
    struct StartRequest {
        PlayPosition from;
        std::optional<Identity> place;
        RingingNotes ringing;
    };

    struct JumpRequest {
        std::optional<PlayPosition> toStep; ///< Empty for a jump to a whole pattern.
        std::optional<int> orderIndex;
        std::optional<Identity> identity;
    };

    /// A jump that waits for the end of the step. It is followed through edits.
    struct Jump {
        std::optional<PlayPosition> toStep;
        std::optional<Identity> pattern;
        std::optional<FollowedPlace> place;
    };

    void followEdits(const Song& song);
    void noteJump(const Song& song);
    void showPosition(const Song& song);
    void begin(const Song& song, std::vector<NoteEvent>& events);
    void startClock(const Song& song);
    void moveOn(const Song& song, int frame, std::vector<NoteEvent>& events);
    bool goToNextStep(const Song& song);
    bool goToStep(const Jump& jump, const Song& song);
    bool goToPlace(const FollowedPlace& place, const Song& song);
    bool goTo(const std::optional<PlayPosition>& position, const Song& song);
    std::optional<PlayPosition> afterPatternEnd(const Song& song) const;
    void playStep(const Song& song, int frame, std::vector<NoteEvent>& events) const;
    void end(PlayState reason, int frame, std::vector<NoteEvent>& events);
    void followTempo(Tempo tempo);
    std::int64_t frameOfTick(std::int64_t tick) const;

    double sampleRate;
    PlayOptions options;
    bool groupIsNew = false;
    PlayState playState = PlayState::stopped;
    PlayPosition current;

    // The pattern that plays, as it was when the song last had it, and its place in the order. The place is
    // empty for a pattern that is played on its own.
    Pattern playingPattern;
    std::optional<FollowedPlace> playingPlace;
    PlaceMemory places;

    std::optional<StartRequest> startRequest;
    std::optional<JumpRequest> jumpRequest;
    std::optional<Jump> waitingJump;
    bool restartRequested = false;
    bool releaseRequested = false;
    bool jumpWasRefused = false;

    std::int64_t framesPlayed = 0;
    std::int64_t patternStartTick = 0;

    // The tempo has been steady since this point. Every start is worked out from here, never from the
    // start before it, so rounding errors cannot add up.
    Tempo steadyTempo{120};
    double steadySinceFrame = 0;
    double steadySinceTick = 0;
};

} // namespace iconsequence
