#include "../files/OwnPresetsOnDisk.h"
#include "../files/Paths.h"
#include "../files/SynthRules.h"

namespace iconsequence {

AppModel::AppModel(std::unique_ptr<juce::PropertySet> settingsToUse, SongFiles filesToUse)
    : settings(std::move(settingsToUse)),
      folders(filesToUse.folders),
      desk(editor, workspace, *settings, std::move(filesToUse)),
      songFinder(realDisk(), songsFolders(folders))
{
    songFinder.otherFolders = [this] { return desk.foldersWithSongs(); };
    desk.songsMayHaveChanged = [this] { songFinder.look(); };
    if (folders.sounds == juce::File{}) {
        ownPresets = std::make_unique<OwnPresetsInMemory>();
    } else {
        auto onDisk = std::make_unique<OwnPresetsOnDisk>(
            folders, soundRulesOf(controlTable()), *settings,
            [this](Question question, auto then) { desk.ask(std::move(question), std::move(then)); });
        desk.finishBeforeClosing(*onDisk);
        ownPresets = std::move(onDisk);
    }
    editor.onChange = [this] {
        engine.setSong(editor.snapshot());
        desk.songChanged();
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

void AppModel::openMidi(std::unique_ptr<MidiInputs> inputs)
{
    midi.open(std::move(inputs));
    if (const auto problem = midi.problem(); problem.isNotEmpty())
        workspace.say(problem);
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
            .midi = midi,
            .settings = *settings,
            .panels = panels,
            .desk = desk,
            .songFinder = songFinder,
            .ownPresets = *ownPresets};
}

void AppModel::changeListenerCallback(juce::ChangeBroadcaster*)
{
    sound.choice().save(*settings);
}

} // namespace iconsequence
