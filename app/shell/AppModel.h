#pragma once

namespace iconsequence {

// Everything behind the screens, wired together: the open song, the engine that plays it, the
// sound device and the settings. It works without a window.
class AppModel final : private juce::ChangeListener {
public:
    explicit AppModel(std::unique_ptr<juce::PropertySet> settingsToUse);
    ~AppModel() override;

    // Starts sound with the settings from last time.
    void openSound();

    // Call once per screen refresh.
    void refreshHeardPlayhead();

    AppContext contextWith(PanelHost&);

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    std::unique_ptr<juce::PropertySet> settings;
    Editor editor;
    LiveEngine engine;
    juce::ChangeBroadcaster songChanges;
    HeardPlayhead heard;
    juce::ChangeBroadcaster heardChanges;
    Toggles toggles{*settings};
    Workspace workspace{editor, engine, heard, heardChanges, songChanges, toggles};
    EngineSource engineSource{engine};
    SoundOutput sound{engineSource};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AppModel)
};

} // namespace iconsequence
