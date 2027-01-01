#pragma once

namespace iconsequence {

template <typename Content>
class OwnPresetsOf;
using OwnPresets = OwnPresetsOf<Instrument>;
class OwnEffects;
class OwnSkins;
class McpServer;
class PanelHost;
class SongDesk;

// Everything an area may use from the rest of the app. The shell owns it all, and it
// outlives every area.
struct AppContext {
    // The open song. Change it only with editor.apply(), so that undo works.
    Editor& editor;

    // Play, stop and keys. The shell sends it the song after every change. Its own playhead runs
    // ahead of the ears, so screens show `heard` instead.
    LiveEngine& engine;

    // The step that is heard now, kept up to date once per screen refresh.
    const HeardPlayhead& heard;

    // Tells its listeners at once, on the screen's thread, whenever `heard` changed: a new step,
    // starting, jumping or stopping, or a command that the engine has carried out.
    juce::ChangeBroadcaster& heardChanges;

    // Tells its listeners, on the screen's thread, after the song changed in any way: an edit,
    // undo, redo or another song. Several quick changes may arrive as one message.
    juce::ChangeBroadcaster& songChanges;

    // The cursor, selection, shown pattern and transport, shared by the grid, controls and keys.
    Workspace& workspace;

    // How the person likes the app to work: the switches behind the Options button.
    Toggles& toggles;

    // The sound device, its buffer, dropouts and delay.
    SoundOutput& sound;

    // How loud the person hears everything. Master in the mixer is another volume, which belongs to the song.
    ListeningVolume& listeningVolume;

    // The MIDI keyboards, and everything that they send.
    MidiKeyboards& midi;

    // Remembered between runs and not part of a song, such as toggles. Name keys "area.setting".
    juce::PropertySet& settings;

    // Opens large panels, windows and questions over the page.
    PanelHost& panels;

    // New, Open, Save and everything else about whole songs.
    SongDesk& desk;

    // The sounds that the person has saved.
    OwnPresets& ownPresets;

    // The presets that the person has saved for the effects.
    OwnEffects& ownEffects;

#if !defined(__EMSCRIPTEN__)
    // The skins that the person has made.
    OwnSkins& ownSkins;

    // Embedded local-only (127.0.0.1) MCP server.
    McpServer& mcp;
#endif
};

} // namespace iconsequence
