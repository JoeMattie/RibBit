#pragma once

#include "core/playback/NoteEvent.h"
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
/// Every function is safe on the sound thread.
class Sequencer {
public:
    explicit Sequencer(double sampleRateToUse = 44100.0) : sampleRate(sampleRateToUse) {}

    /// Goes on where another sequencer is, for a change of sample rate. A step that plays starts again,
    /// and a jump that waits for its end still comes. The options are not taken over.
    void carryOnFrom(const Sequencer& old);

    /// Starts at this step at the beginning of the next block. While playing, it starts again from there.
    void play(const PlayPosition& from, RingingNotes ringing = RingingNotes::letGo);

    /// While playing, lets the step that plays now end and goes on from this one, in time. It is
    /// ignored if the step is on or after a pattern break by then. While stopped, it does nothing.
    void jumpTo(const PlayPosition& to);

    /// Lets go of every track at the beginning of the next block.
    void stop();

    void setOptions(PlayOptions newOptions) { options = newOptions; }

    /// Carries out play() and stop() now, at the beginning of the next block. render() does it too, so
    /// call this only when something else has to come after them.
    void carryOutRequests(const Song& song, std::vector<NoteEvent>& events);

    /// Moves on by one block of any size and adds its events to the end of the list, in time order.
    /// The song may differ from the last call: edits, tempo and shuffle take effect as they come.
    /// Nothing is allocated when the list has room for mostEvents().
    void render(const Song& song, int frameCount, std::vector<NoteEvent>& events);

    PlayState state() const { return playState; }

    /// The step that plays now, or that played last.
    const PlayPosition& position() const { return current; }

    static std::size_t mostEvents(int frameCount, double sampleRate);

private:
    void begin(const Song& song, std::vector<NoteEvent>& events);
    void moveOn(const Song& song, int frame, std::vector<NoteEvent>& events);
    std::optional<PlayPosition> takeNextPosition(const Song& song);
    void playStep(const Song& song, int frame, std::vector<NoteEvent>& events) const;
    void end(PlayState reason, int frame, std::vector<NoteEvent>& events);
    void followTempo(Tempo tempo);
    std::int64_t frameOfTick(std::int64_t tick) const;

    double sampleRate;
    PlayOptions options;
    PlayState playState = PlayState::stopped;
    PlayPosition current;
    std::optional<PlayPosition> startRequest;
    RingingNotes ringingAtStart = RingingNotes::letGo;
    std::optional<PlayPosition> jumpRequest;
    bool releaseRequested = false;

    std::int64_t framesPlayed = 0;
    std::int64_t patternStartTick = 0;

    // The tempo has been steady since this point. Every start is worked out from here, never from the
    // start before it, so rounding errors cannot add up.
    Tempo steadyTempo{120};
    double steadySinceFrame = 0;
    double steadySinceTick = 0;
};

} // namespace iconsequence
