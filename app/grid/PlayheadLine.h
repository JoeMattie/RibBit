#pragma once

#include "../controls/Workspace.h"
#include "GridLayout.h"
#include "LineMotion.h"

namespace iconsequence {

struct AppContext;

// The playhead as a thin white line over all eight tracks. It is at the left edge of a step when the notes of that
// step are heard, and takes as long as the step to cross it. While nothing plays, it waits at the start of the step
// where the playhead is.
//
// It lies on top of the grid and draws nothing else. So when it moves, only two narrow strips are drawn again.
class PlayheadLine final : public juce::Component, private Workspace::Listener, private Toggles::Listener {
public:
    explicit PlayheadLine(AppContext&);
    ~PlayheadLine() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    // Moves the line to what is heard at this moment. Happens by itself at every refresh of the screen.
    void follow(LineMotion::Clock::time_point now, double deviceDelaySeconds);

    // The middle of the line. Empty while it is hidden.
    std::optional<float> x() const { return shownAt; }

private:
    std::optional<float> placeNow() const;
    void refresh();

    void shownPatternChanged() override { refresh(); }
    void playheadMoved() override { refresh(); }
    void modeChanged() override { refresh(); }
    void togglesChanged() override { refresh(); }

    LiveEngine& engine;
    const HeardPlayhead& heard;
    Workspace& workspace;
    Toggles& toggles;

    LineMotion motion;
    juce::Rectangle<float> slots;
    std::optional<float> shownAt;
    juce::VBlankAttachment everyRefresh;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayheadLine)
};

} // namespace iconsequence
