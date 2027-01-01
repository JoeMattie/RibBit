#pragma once

namespace iconsequence {

// Everything behind the screens, wired together: the open song, the engine that plays it, the
// sound device, the song files and the settings. It works without a window.
class AppModel final : private juce::ChangeListener {
public:
    // Without files to use, nothing is ever read from the disk or written to it. That is for checks and tests.
#if defined(__EMSCRIPTEN__)
    explicit AppModel(std::unique_ptr<juce::PropertySet> settingsToUse);
#else
    explicit AppModel(std::unique_ptr<juce::PropertySet> settingsToUse, SongFiles filesToUse = SongFiles::none());
#endif
    ~AppModel() override;

    // Gives the app the colours from last time. Call it before there is a page.
    void useChosenSkin() const;

    // Starts sound with the settings from last time.
    void openSound();

    // Opens the MIDI keyboards that are connected now and those that come later, and says so when one cannot be used. A
    // slow driver holds up the screen here, so call it when the window is there. Without this call, none is ever
    // opened.
    void openMidi(std::unique_ptr<MidiInputs>);

    // Call once per screen refresh.
    void refreshHeardPlayhead();

    AppContext contextWith(PanelHost&);
    SongDesk& songDesk() { return desk; }
#if !defined(__EMSCRIPTEN__)
    McpServer& mcp() { return *mcpServer; }
#endif

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void openOwnFiles();
    std::unique_ptr<OwnEffects> openEffects();

    std::unique_ptr<juce::PropertySet> settings;
    const AppFolders folders;
    Editor editor;
    LiveEngine engine;
    juce::ChangeBroadcaster songChanges;
    HeardPlayhead heard;
    juce::ChangeBroadcaster heardChanges;
    Toggles toggles{*settings};
    Workspace workspace{editor, engine, heard, heardChanges, songChanges, toggles};
    MidiKeyboards midi;
    ListeningVolume listeningVolume{*settings};
    EngineSource engineSource{engine, listeningVolume};
    SongDesk desk;
    std::unique_ptr<OwnPresets> ownPresets;
    std::unique_ptr<OwnEffects> ownEffects;
#if !defined(__EMSCRIPTEN__)
    const std::unique_ptr<OwnSkins> ownSkins;
#endif
    std::unique_ptr<SoundAheadThread> soundAhead;
    SoundOutput sound{engineSource}; // Goes first. The files above can take a while, and nothing must sound then.
#if !defined(__EMSCRIPTEN__)
    std::unique_ptr<McpServer> mcpServer; // Destroyed first so worker stops before any referenced model member goes.
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AppModel)
};

} // namespace iconsequence
