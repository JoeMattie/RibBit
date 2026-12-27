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
    const bool isPlaying = workspace.isPlaying();
    const juce::String word = isPlaying ? "Stop" : "Play";
    juce::String label = word, explanation = "The space bar does the same";
    if (workspace.isAtHalfSpeed()) { // The button that switches it off can be covered, and this one never is.
        label << juce::String::fromUTF8(" ½");
        explanation << juce::String::fromUTF8(". The song plays at half speed until you switch off ½ Speed");
    }
    change(isPlaying ? Icon::stop : Icon::play, label, word, explanation);
    setOn(isPlaying);
}

} // namespace iconsequence
