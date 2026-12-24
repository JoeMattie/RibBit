namespace iconsequence {

AppModel::AppModel(std::unique_ptr<juce::PropertySet> settingsToUse) : settings(std::move(settingsToUse))
{
    editor.onChange = [this] {
        engine.setSong(editor.snapshot());
        songChanges.sendChangeMessage();
    };
    engine.setSong(editor.snapshot());
}

AppModel::~AppModel()
{
    sound.removeChangeListener(this);
}

void AppModel::openSound()
{
    sound.open(SoundChoice::load(*settings));
    sound.addChangeListener(this);
}

void AppModel::refreshHeardPlayhead()
{
    if (heard.update(engine.playhead(), HeardPlayhead::Clock::now(), sound.delaySeconds()))
        heardChanges.sendSynchronousChangeMessage();
}

AppContext AppModel::contextWith(PanelHost& panels)
{
    return {.editor = editor,
            .engine = engine,
            .heard = heard,
            .heardChanges = heardChanges,
            .songChanges = songChanges,
            .workspace = workspace,
            .toggles = toggles,
            .sound = sound,
            .settings = *settings,
            .panels = panels};
}

void AppModel::changeListenerCallback(juce::ChangeBroadcaster*)
{
    sound.choice().save(*settings);
}

} // namespace iconsequence
