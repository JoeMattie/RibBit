#include "PlayButton.h"

namespace iconsequence {

PlayButton::PlayButton(Workspace& workspaceToPlay) : ToolButton(Icon::play, "", ""), workspace(workspaceToPlay)
{
    setSignColour(&look::Skin::ribbitGreen);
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
    // The buttons that switch these off can be covered, and this one never is.
    if (workspace.isAtHalfSpeed()) {
        label << juce::String::fromUTF8(" ½");
        explanation << juce::String::fromUTF8(". The song plays at half speed until you switch off ½ Speed");
    }
    if (workspace.isReversed())
        explanation << ". The song plays backwards until you switch off Reverse";
    const auto triangle = workspace.isReversed() ? Icon::playBackwards : Icon::play;
    change(isPlaying ? Icon::stop : triangle, label, word, explanation);
    setOn(isPlaying);
}

} // namespace iconsequence
