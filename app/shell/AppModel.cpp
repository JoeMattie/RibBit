#include "../files/NewProject.h"
#include "../files/OwnPresetsOnDisk.h"
#include "../files/OwnSkins.h"
#include "../files/Paths.h"
#include "../files/SongTemplate.h"
#include "../files/SynthRules.h"
#include "../look/Skins.h"
#include "../mixer/OwnEffects.h"

namespace iconsequence {

#if defined(__EMSCRIPTEN__)
AppModel::AppModel(std::unique_ptr<juce::PropertySet> settingsToUse)
    : settings(std::move(settingsToUse)), editor(makeNewProject()), desk(editor, workspace),
      ownPresets(std::make_unique<OwnPresetsInMemory>()), ownEffects(std::make_unique<OwnEffects>())
{
#else
AppModel::AppModel(std::unique_ptr<juce::PropertySet> settingsToUse, SongFiles filesToUse)
    : settings(std::move(settingsToUse)),
      folders(filesToUse.folders),
      editor(prepareStartingSong(*settings, filesToUse)),
      desk(editor, workspace, *settings, std::move(filesToUse)),
      ownSkins(std::make_unique<OwnSkins>(
          folders, *settings, [this](Question question, auto then) { desk.ask(std::move(question), std::move(then)); }))
{
    openOwnFiles();
#endif
    editor.onChange = [this] {
        engine.setSong(editor.snapshot());
        desk.songChanged();
        songChanges.sendChangeMessage();
    };
    engine.setSong(editor.snapshot());
#if !defined(__EMSCRIPTEN__)
    mcpServer = std::make_unique<McpServer>(
        mcp::ToolContext{.editor = editor,
                         .engine = engine,
                         .heard = heard,
                         .workspace = workspace,
                         .toggles = toggles,
                         .desk = desk,
                         .ownPresets = *ownPresets,
                         .ownEffects = *ownEffects,
                         .settings = *settings,
                         .songChanges = songChanges,
                         .heardChanges = heardChanges},
        *settings);
#endif
}

AppModel::~AppModel()
{
    sound.removeChangeListener(this);
}

#if !defined(__EMSCRIPTEN__)
void AppModel::openOwnFiles()
{
    if (folders.sounds == juce::File{}) {
        ownPresets = std::make_unique<OwnPresetsInMemory>();
    } else {
        auto onDisk = std::make_unique<OwnPresetsOnDisk>(
            folders, soundRulesOf(controlTable()), *settings,
            [this](Question question, auto then) { desk.ask(std::move(question), std::move(then)); });
        desk.finishSoundsBeforeClosing(*onDisk);
        ownPresets = std::move(onDisk);
    }
    ownEffects = folders.effects == juce::File{} ? std::make_unique<OwnEffects>() : openEffects();
}

std::unique_ptr<OwnEffects> AppModel::openEffects()
{
    // Their folders are all in one, and mostly all of them can be read or none.
    const auto wasTold = std::make_shared<bool>(false);
    return std::make_unique<OwnEffects>([this, wasTold](const Effect& kind) {
        using OnDisk = OwnPresetsOnDiskOf<NamedEffect>;
        auto list = std::make_unique<OnDisk>(
            folders, OnDisk::Rules{kind.index(), OwnEffects::folderOf(kind)}, *settings,
            [this](Question question, auto then) { desk.ask(std::move(question), std::move(then)); });
        list->isNotReadable = [wasTold, all = list.get()](const Error& error) {
            if (!std::exchange(*wasTold, true))
                all->sayItIsNotReadable(error);
        };
        desk.finishPresetsBeforeClosing(*list);
        return list;
    });
}

#endif
void AppModel::useChosenSkin() const
{
    look::changeSkin(look::chosenSkin(*settings).skin);
}

void AppModel::openSound()
{
    engine.keepSound();
    soundAhead = std::make_unique<SoundAheadThread>(engine);
    sound.open(SoundChoice::load(*settings));
    sound.addChangeListener(this);
}

void AppModel::openMidi(std::unique_ptr<MidiInputs> inputs)
{
    midi.onRefused = [this](const juce::String& problem) { workspace.say(problem); };
    midi.open(std::move(inputs));
}

void AppModel::refreshHeardPlayhead()
{
    // Between two looks, one song can take over from the other. The one that takes over is looked at last, or else none
    // of them would play for a moment.
    auto inBackground = engine.playheadInBackground();
    const auto inView = engine.playhead();
    if (inBackground.isTakingOver)
        inBackground = engine.playheadInBackground();
    const auto now = HeardPlayhead::Clock::now();
    if (heard.update(inView, now, sound.delaySeconds(), inBackground))
        heardChanges.sendSynchronousChangeMessage();
    workspace.refreshHeardControls(now);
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
            .listeningVolume = listeningVolume,
            .midi = midi,
            .settings = *settings,
            .panels = panels,
            .desk = desk,
            .ownPresets = *ownPresets,
            .ownEffects = *ownEffects,
#if !defined(__EMSCRIPTEN__)
            .ownSkins = *ownSkins,
            .mcp = *mcpServer,
#endif
    };
}

void AppModel::changeListenerCallback(juce::ChangeBroadcaster*)
{
    sound.choice().save(*settings);
}

} // namespace iconsequence
