#pragma once

#include "../controls/Workspace.h"
#include "GridLayout.h"
#include "LineMotion.h"

namespace iconsequence {

struct GridContext {
    Editor& editor;
    LiveEngine& engine;
    const HeardPlayhead& heard;
    juce::ChangeBroadcaster& songChanges;
    Workspace& workspace;
    Toggles& toggles;
};

// Lets the line move at most about 100 times a second. A faster screen skips refreshes at an even rhythm: 144 a second
// make 72 moves. On a Mac each move takes 1.7 ms of processor time, however narrow the line is.
class MovePace {
public:
    // Call this at every refresh of the screen, with its time in seconds.
    bool isTimeToMove(double refreshTime);

private:
    double lastMove = 0;
};

// The playhead as a thin white line over all tracks. It is at the left edge of a step when the notes of that
// step are heard, and takes as long as the step to cross it. While nothing plays, it waits at the start of the step
// where the playhead is.
//
// When the song that plays is not the one in view, it crosses the steps of the one in view as that song plays them.
//
// It lies on top of the grid and draws nothing else. So when it moves, only two narrow strips are drawn again.
class PlayheadLine final : public juce::Component, private Workspace::Listener, private Toggles::Listener {
public:
    explicit PlayheadLine(GridContext);
    ~PlayheadLine() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    // Moves the line to what is heard at this moment. Happens by itself, as often as MovePace lets it.
    void follow(LineMotion::Clock::time_point now);

    // The middle of the line. Empty while it is hidden.
    std::optional<float> x() const { return shownAt; }

    // What the line lies over, with its dark edges. Empty while it is hidden.
    juce::Rectangle<int> coveredArea() const;

private:
    std::optional<float> placeNow() const;
    double stepsNow() const;
    void refresh();

    void otherSongInView() override { motion.changeSongs(); }
    void shownPlaceChanged() override { refresh(); }
    void playheadMoved() override { refresh(); }
    void modeChanged() override { refresh(); }
    void togglesChanged() override { refresh(); }

    LiveEngine& engine;
    const HeardPlayhead& heard;
    Workspace& workspace;
    Toggles& toggles;

    LineMotion motion;
    MovePace pace;
    juce::Rectangle<float> slots;
    std::optional<float> shownAt;
    juce::VBlankAttachment everyRefresh;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayheadLine)
};

} // namespace iconsequence
