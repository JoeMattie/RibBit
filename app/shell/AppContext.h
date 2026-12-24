#pragma once

namespace iconsequence {

class PanelHost;

// Everything an area may use from the rest of the app. The shell owns it all, and it
// outlives every area.
struct AppContext {
    // The open song. Change it only with editor.apply(), so that undo works.
    Editor& editor;

    // Play, stop, keys and the playhead. The shell sends it the song after every change.
    LiveEngine& engine;

    // Tells its listeners, on the screen's thread, after the song changed in any way: an edit,
    // undo, redo or another song. Several quick changes may arrive as one message.
    juce::ChangeBroadcaster& songChanges;

    // The sound device, its buffer, dropouts and delay. LiveEngine::playhead() is the step being
    // worked out. The listener hears it sound.delaySeconds() later.
    SoundOutput& sound;

    // Remembered between runs and not part of a song, such as toggles. Name keys "area.setting".
    juce::PropertySet& settings;

    // Opens a large panel over the lower part of the page.
    PanelHost& panels;
};

} // namespace iconsequence
