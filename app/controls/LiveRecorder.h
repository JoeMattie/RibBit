#pragma once

#include "TakeStandIn.h"
#include "synth/engine/LiveEngine.h"

#include <optional>

namespace iconsequence {

/// Puts what is played on the keys during playback into the song. Each take is one undo step.
///
/// The engine decides which step a key belongs to, and the core's Take decides what is written there. This
/// takes it from the one to the other, from the screen's thread.
class LiveRecorder final : private juce::Timer {
public:
    LiveRecorder(Editor&, LiveEngine&);

    /// Says why something that was played is not in the song.
    std::function<void(const juce::String&)> onProblem;

    /// Whether the engine should collect what is played. It does so only while the song plays.
    void setCollecting(bool);
    void setPlayOptions(PlayOptions options) { playOptions = options; }
    void setOldNotes(OldNotes);

    /// Starts a take. If the last one is still waiting for its end, that ends first.
    void begin();
    /// Ends the take as soon as the engine has reported everything up to now. Call it after the command that
    /// ends the take: stopping the song, or setCollecting(false).
    void end();
    /// Ends the take without waiting. Needed before anything else happens to the song's history.
    void endNow();
    /// Whether a take runs that has not been told to end.
    bool isRunning() const { return take && !endsAtLatest; }

private:
    void tellEngine();
    void write();
    bool hasEngineCaughtUp() const { return engineCollects == shouldCollect && engine.settled(); }
    void timerCallback() override;

    Editor& editor;
    LiveEngine& engine;
    PlayOptions playOptions;
    RecordOptions recordOptions;

    std::optional<Take> take;
    std::optional<LiveEngine::Clock::time_point> endsAtLatest; // While the take waits for its end.
    bool shouldCollect = false;
    bool engineCollects = false; // What the engine was told. It can refuse, and is then asked again.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LiveRecorder)
};

} // namespace iconsequence
