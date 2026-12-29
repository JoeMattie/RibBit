#pragma once

#include "ToolButton.h"
#include "Workspace.h"

namespace iconsequence {

/// Play, which turns into Stop while the song plays. Both show it when half speed is on, and the triangle of Play
/// points to the left when Reverse is.
class PlayButton final : public ToolButton, private Workspace::Listener {
public:
    explicit PlayButton(Workspace&);
    ~PlayButton() override;

private:
    void refresh();
    void modeChanged() override { refresh(); }

    Workspace& workspace;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlayButton)
};

} // namespace iconsequence
