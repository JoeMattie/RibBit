#include "PlayButton.h"

namespace iconsequence {

PlayButton::PlayButton(Workspace& workspaceToPlay) : ToolButton(Icon::play, "", ""), workspace(workspaceToPlay)
{
    setSignColour(look::colour::ribbitGreen);
    onClick = [this] { workspace.togglePlay(); };
    workspace.addListener(this);
    refresh();
}

PlayButton::~PlayButton()
{
    workspace.removeListener(this);
}

void PlayButton::refresh()
{
    constexpr auto spaceDoesTheSame = "The space bar does the same";
    if (workspace.isPlaying())
        change(Icon::stop, "Stop", "Stop", spaceDoesTheSame);
    else
        change(Icon::play, "Play", "Play", spaceDoesTheSame);
    setOn(workspace.isPlaying());
}

} // namespace iconsequence
