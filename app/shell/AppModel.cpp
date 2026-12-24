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

AppContext AppModel::contextWith(PanelHost& panels)
{
    return {editor, engine, songChanges, sound, *settings, panels};
}

void AppModel::changeListenerCallback(juce::ChangeBroadcaster*)
{
    sound.choice().save(*settings);
}

} // namespace iconsequence
