#include "KeyPlayer.h"

namespace iconsequence {

KeyPlayer::KeyPlayer(LiveEngine& engineToUse, Workspace& workspaceToUse)
    : engine(engineToUse), workspace(workspaceToUse)
{
}

void KeyPlayer::press(Pitch pitch)
{
    const int track = workspace.cursor().track;
    if (sounding && sounding->track != track)
        silence();
    engine.keyDown(track, workspace.nextNote(pitch));
    sounding = Sounding{track, pitch};
    if (workspace.isWriting())
        workspace.enterNote(pitch);
}

void KeyPlayer::release(Pitch pitch)
{
    if (sounding && sounding->pitch == pitch)
        silence();
}

void KeyPlayer::silence()
{
    if (sounding)
        engine.keyUp(sounding->track);
    sounding.reset();
}

} // namespace iconsequence
