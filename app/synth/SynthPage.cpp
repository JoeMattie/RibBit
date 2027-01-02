#include "SynthPage.h"
#include "../controls/MeantSwitch.h"
#include "../controls/ToolButton.h"
#include "InstrumentKnobs.h"
#include "ToText.h"
#include "core/edit/InstrumentCommands.h"

namespace iconsequence {

namespace {
constexpr int titleGap = 4;
constexpr int saveWidth = 68;
constexpr int holdWidth = 94;

constexpr auto howToSave =
    "Keeps your changes in the sound that this one came from. A sound from Defaults goes into This song.";
constexpr auto howToSaveAs = "Keeps this sound under a name, in this song or in a folder of your own";
constexpr auto whySaveIsOff =
    "Off while you are drawing a wave that has no name yet. Select an empty slot to go on with it.";

// Unless a folder of their own is open, or somebody chooses one. So a sound goes along when they give away the song.
const SoundFolder whereToSave{SoundFolder::Kind::song};

// What a click on such a switch changes: this sound or an automation note, and from which state.
struct SoundSwitchPlace {
    std::optional<OpenInstrument::SoundAt> sound;
    std::optional<AutomationInput> note;
    bool isOn;

    bool operator==(const SoundSwitchPlace&) const = default;
};

// Switches something for the whole sound.
class SoundSwitch final : public MeantSwitch<juce::ToggleButton, SoundSwitchPlace> {
public:
    using IsOn = bool (OpenInstrument::*)() const;
    using Switch = void (OpenInstrument::*)(bool);

    // Without a control when automation cannot move it.
    SoundSwitch(const juce::String& name, OpenInstrument& openInstrument, IsOn askIt, Switch switchIt,
                const ControlInfo* switchedControl = nullptr)
        : MeantSwitch(name), instrument(openInstrument), isOn(askIt), setOn(switchIt)
    {
        look::putLabelAbove(*this);
        placeNow = [this, switchedControl]() -> SoundSwitchPlace {
            const auto here = switchedControl != nullptr ? instrument.controlHere(*switchedControl) : std::nullopt;
            return {instrument.soundHere(), here ? here->note : std::nullopt, (instrument.*isOn)()};
        };
        if (switchedControl != nullptr)
            keepStill = [this, switchedControl] { return instrument.keepStill(*switchedControl); };
    }

    void refresh()
    {
        setEnabled(instrument.sound() != nullptr);
        setToggleState((instrument.*isOn)(), juce::dontSendNotification);
    }

    void clicked() override
    {
        if (isStillMeant())
            (instrument.*setOn)(getToggleState());
        refresh(); // It can be refused.
    }

private:
    OpenInstrument& instrument;
    IsOn isOn;
    Switch setOn;
};

class SoundArrow final : public PreviewButton<ArrowButton> {
public:
    SoundArrow(OpenInstrument& instrument, NotePreview& player, Points points)
        : PreviewButton(player, points == Points::left ? "Previous sound" : "Next sound", points)
    {
        const int step = points == Points::left ? -1 : 1;
        begin = [&instrument, &player, step] {
            const auto next = instrument.nextPreset(step);
            return next ? player.holdPreset(std::cref(*next->sound), false) : Press::none;
        };
        onClick = [this, &instrument, &player, step] {
            const bool wasPointerPress = end();
            instrument.loadNext(step);
            if (!wasPointerPress)
                player.hearChosenPreset();
        };
    }
};
} // namespace

class SynthPage::TitleRow final : public juce::Component {
public:
    TitleRow(OpenInstrument& openInstrument, AppContext& context, NotePreview& notePreview,
             const WaveDrawing& waveDrawing, juce::TextButton& listButton)
        : naming(openInstrument.presets(), NameEntry::Names::sounds),
          folderNaming(openInstrument.presets(), NameEntry::Names::folders),
          namingWave(openInstrument.waves(), NameEntry::Names::sounds),
          instrument(openInstrument),
          drawing(waveDrawing),
          listSet(listButton),
          picker(openInstrument, context, InstrumentPicker::Place::editPanel),
          previous(openInstrument, notePreview, ArrowButton::Points::left),
          next(openInstrument, notePreview, ArrowButton::Points::right),
          hold(notePreview)
    {
        setTitle("Sound");
        set.setTooltip("Confirm this instrument and return to playing");
        set.onClick = [this, &context, pad = context.workspace.targetedPad(), song = context.workspace.songsShown()] {
            if (pad && song == context.workspace.songsShown() && !instrument.belongsToTrack()) {
                const auto chosen = instrument.number();
                if (context.editor.song().padInstrument(*pad) != chosen &&
                    !context.workspace.change(assignPad(*pad, chosen)))
                    return;
            }
            context.panels.returnToPlaying(PanelHost::Exit::set);
        };
        listSet.onClick = set.onClick;
        listSet.setTooltip(set.getTooltip());
        close.setSignColour(&look::Skin::ribbitRed);
        close.onClick = [&context] { context.panels.returnToPlaying(PanelHost::Exit::set); };
        save.setTitle("Save sound"); // The song has a Save too.
        drum.setTooltip("Marks this sound as a drum. It changes nothing you hear: transposing leaves drums alone.");
        arp.setTooltip(toText(controlInfo(Control::arpeggio).explanation));
        arp.rightClick.action = [this] { return instrument.takeOutOfNote(controlInfo(Control::arpeggio)); };
        naming.onClose = [this] {
            showNaming(false);
            onNamingEnd();
        };
        folderNaming.onClose = [this] {
            showNamingFolder(false);
            naming.takeKeyboard();
        };

        for (auto* component : std::initializer_list<juce::Component*>{&picker, &set, &previous, &name, &next, &save,
                                                                       &saveAs, &drum, &arp, &hold, &close})
            addAndMakeVisible(component);
        addChildComponent(knobs);
        addChildComponent(hint);
        addChildComponent(done);
        addChildComponent(takeOff);
        done.onClick = [this] { instrument.knobs().done(); };
        takeOff.onClick = [this] { instrument.knobs().takeOff(); };
        knobs.setTooltip("Tie a slider to a knob of your MIDI keyboard");
        addChildComponent(naming);
        addChildComponent(folderNaming);
        addChildComponent(namingWave);
    }

    void refresh(bool listIsOpen)
    {
        const auto* sound = instrument.sound();
        picker.refresh();
        name.showName(instrument.soundLabel(), listIsOpen ? "Return to playing" : "Shows all sounds to choose from");
        name.setToggleState(listIsOpen, juce::dontSendNotification);
        const auto isDrawingUnfinished = drawing.isWaiting(); // The sound has it already, although nothing shows it.
        set.setEnabled(sound != nullptr);
        save.setEnabled(instrument.canSave() && !isDrawingUnfinished);
        saveAs.setEnabled(sound != nullptr && !isDrawingUnfinished);
        save.setTooltip(isDrawingUnfinished ? whySaveIsOff : howToSave);
        saveAs.setTooltip(isDrawingUnfinished ? whySaveIsOff : howToSaveAs);
        drum.refresh();
        arp.refresh();
        const auto isInNote = instrument.isInNote(controlInfo(Control::arpeggio));
        if (std::exchange(arpIsInNote, isInNote) != isInNote) {
            arp.setTooltip(toText(controlInfo(Control::arpeggio).explanation) + (isInNote ? howToTakeOutOfNote : ""));
            repaint(); // The ring around it.
        }
        hold.setEnabled(sound != nullptr);
        namingWave.setReady(drawing.hasWave());
        showsControls = !listIsOpen;
        showLine();
    }

    void followHeard() { arp.refresh(); }

    void showNaming(bool isNaming)
    {
        soundToName = isNaming ? openSound() : std::nullopt;
        showLine();
    }

    // Or a sound that moves to another folder. The line for a sound that is being saved comes back afterwards, with
    // what is on it.
    void showNamingFolder(bool isNaming)
    {
        showsFolderNaming = isNaming;
        showLine();
    }
    bool isNamingFolder() const { return showsFolderNaming; }

    void listChanged()
    {
        if (soundToName)
            naming.listChanged();
        if (isNamingFolder())
            folderNaming.listChanged();
        if (drawing.isOn())
            namingWave.listChanged();
    }

    bool isNaming() const { return soundToName || isNamingFolder(); }
    // False once another sound was chosen. The name that is being typed was not meant for that one.
    bool isNamingOpenSound() const { return soundToName && soundToName == openSound(); }
    // While a sound is being saved.
    std::optional<SoundFolder> folderToSaveIn() const { return soundToName ? naming.folderToSaveIn() : std::nullopt; }

    void resized() override
    {
        auto area = getLocalBounds();
        const auto place = [&area](juce::Component& component, int width, int gapAfter) {
            component.setBounds(area.removeFromLeft(width));
            area.removeFromLeft(gapAfter);
        };
        place(picker, InstrumentPicker::width, look::size::gap);
        naming.setBounds(area);
        folderNaming.setBounds(area);

        const auto placeLast = [&area](juce::Component& component, int width, int gapBefore) {
            component.setBounds(area.removeFromRight(width));
            area.removeFromRight(gapBefore);
        };
        if (instrument.knobs().choosing()) {
            placeLast(done, 76, look::size::gap);
            placeLast(takeOff, 96, look::size::gap);
            hint.setBounds(area);
            return;
        }
        placeLast(close, look::size::touchTarget, titleGap);
        placeLast(hold, holdWidth, titleGap);
        namingWave.setBounds(area);
        if (knobs.isVisible())
            placeLast(knobs, 54, titleGap);
        placeLast(arp, look::size::touchTarget, titleGap);
        placeLast(drum, look::size::touchTarget, titleGap);
        placeLast(saveAs, saveWidth, titleGap);
        placeLast(save, saveWidth, titleGap);
        place(set, picker.copyWidth(), titleGap);
        place(previous, look::size::touchTarget, titleGap);
        next.setBounds(area.removeFromRight(look::size::touchTarget));
        area.removeFromRight(titleGap);
        name.setBounds(area);
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        if (arpIsInNote && arp.isVisible())
            look::drawInNote(g, arp.getBounds());
    }

    std::function<void()> onNamingEnd;
    // Tapped by the page's user, handled by the page.
    SoundNameButton name{"Sound", SoundNameButton::Room::header};
    juce::TextButton knobs{"Knobs"};
    juce::TextButton save{"Save"};
    juce::TextButton saveAs{"Save as"};
    NameEntry naming;
    NameEntry folderNaming;
    NameEntry namingWave;

private:
    // Two sounds may have the same name.
    using NamedSound = std::pair<OpenInstrument::SoundAt, std::string>;

    std::optional<NamedSound> openSound() const
    {
        const auto sound = instrument.soundHere();
        if (!sound)
            return std::nullopt;
        return NamedSound{*sound, instrument.sound()->name};
    }

    void showLine()
    {
        auto& mapping = instrument.knobs();
        const auto choosing = mapping.choosing();
        knobs.setVisible(showsControls && !choosing && !isNaming() && !drawing.isOn() && mapping.available());
        done.setVisible(choosing);
        takeOff.setVisible(mapping.canTakeOff());
        hint.setVisible(choosing);
        hint.setText(mapping.hint(), juce::dontSendNotification);
        folderNaming.setVisible(isNamingFolder());
        naming.setVisible(soundToName && !isNamingFolder());
        namingWave.setVisible(!isNaming() && drawing.isOn());
        for (auto* component :
             std::initializer_list<juce::Component*>{&set, &previous, &name, &next, &save, &saveAs, &drum, &arp, &close})
            component->setVisible(!choosing && !isNaming() && !drawing.isOn());
        listSet.setEnabled(set.isVisible() && set.isEnabled());
        hold.setVisible(!choosing && !isNaming()); // One wants to hear what one draws.
        resized();
    }

    OpenInstrument& instrument;
    const WaveDrawing& drawing;
    juce::TextButton& listSet;
    juce::TextButton set{"Set"};
    std::optional<NamedSound> soundToName;
    bool showsFolderNaming = false;
    InstrumentPicker picker;
    ToolButton close{Icon::clear, "Close", "Close", "Return to playing without assigning a pad"};
    SoundArrow previous, next;
    SoundSwitch drum{"Drum", instrument, &OpenInstrument::isDrum, &OpenInstrument::setDrum};
    SoundSwitch arp{"Arp", instrument, &OpenInstrument::isArpeggiatorOn, &OpenInstrument::setArpeggiator,
                    &controlInfo(Control::arpeggio)};
    bool arpIsInNote = false;
    HoldToHearButton hold;
    bool showsControls = true;
    juce::Label hint;
    juce::TextButton done{"Done"}, takeOff{"Take off"};
};

SynthPage::SynthPage(AppContext& context, OpenInstrument& openInstrument, Shows showsFirst)
    : instrument(openInstrument),
      workspace(context.workspace),
      songChanges(context.songChanges),
      preview(context),
      drawing(context, openInstrument),
      controls(openInstrument, preview, drawing),
      sounds(openInstrument, preview, context.settings),
      title(std::make_unique<TitleRow>(openInstrument, context, preview, drawing, sounds.setInstrument)),
      wanted(showsFirst)
{
    setTitle("Edit instrument");
    title->knobs.onClick = [this] {
        controls.letGo();
        instrument.knobs().begin();
    };
    instrument.knobs().onPosition = [this] { controls.repaint(); };
    instrument.knobs().onChange = [this] {
        title->refresh(sounds.isVisible());
        controls.repaint();
    };
    title->name.onClick = [this, &context] { toggleSounds(context.panels); };
    title->save.onClick = [this] { save(); };
    title->saveAs.onClick = [this] {
        refresh();
        if (!title->saveAs.isEnabled())
            return;
        const auto open = sounds.isVisible() ? sounds.openOwnFolder() : std::nullopt;
        const auto folder = open.value_or(whereToSave);
        startSavingAs(folder, instrument.suggestName(folder));
    };
    sounds.onDone = [this] { show(Shows::controls); };
    sounds.onRename = [this] { startRenaming(); };
    sounds.onNewFolder = [this] { startNewFolder(); };
    sounds.onRenameFolder = [this](const std::string& folder) { startRenamingFolder(folder); };
    sounds.onDrop = [this](const auto& sound, const SoundFolder& folder) { dropSound(sound, folder); };
    sounds.onSaveInto = [this](const SoundFolder& folder) {
        title->naming.saveInto(folder, instrument.suggestName(folder));
        refresh();
    };
    title->onNamingEnd = [this] { refresh(); };
    title->namingWave.onClose = [this] { drawing.cancel(); };
    controls.onDraw = [this] { refresh(); };
    drawing.onBeginOrEnd = [this] { drawingBeganOrEnded(); };
    addChildComponent(controls);
    addChildComponent(sounds);

    songChanges.addChangeListener(this);
    instrument.presets().own().changes.addChangeListener(this);
    workspace.addListener(this);
    refresh();
}

SynthPage::~SynthPage()
{
    instrument.knobs().onPosition = [] {};
    instrument.knobs().onChange = [] {};
    instrument.knobs().done();
    drawing.onBeginOrEnd = [] {};
    drawing.cancel();
    instrument.setSolo(false); // Nothing would show any more why the others are silent.
    workspace.removeListener(this);
    instrument.presets().own().changes.removeChangeListener(this);
    songChanges.removeChangeListener(this);
}

juce::Component& SynthPage::titleRow()
{
    return *title;
}

bool SynthPage::goBack()
{
    if (instrument.knobs().choosing()) {
        instrument.knobs().done();
        return true;
    }
    const auto wasDrawing = drawing.isOn();
    drawing.cancel();
    return wasDrawing;
}

void SynthPage::toggleSounds(PanelHost& panels)
{
    if (sounds.isVisible())
        return panels.returnToPlaying(PanelHost::Exit::set);
    drawing.cancel();
    show(Shows::sounds);
}

void SynthPage::show(Shows view)
{
    wanted = view;
    isChoosingForNew = false;
    title->showNamingFolder(false);
    refresh();
}

void SynthPage::changeListenerCallback(juce::ChangeBroadcaster*)
{
    title->listChanged(); // The song keeps some of the sounds too.
    refresh();
}

void SynthPage::refresh()
{
    instrument.followSong();
    drawing.followSong();
    const auto number = instrument.number();
    const auto* sound = instrument.sound();
    const auto identity = sound != nullptr ? std::optional{sound->sound} : std::nullopt;
    const auto numberBefore = std::exchange(numberOnPage, number);
    const auto numberChanged = numberBefore != number;
    const auto soundChanged = std::exchange(soundOnPage, identity) != identity;
    const auto songChanged = std::exchange(songsShown, workspace.songsShown()) != workspace.songsShown();
    if (numberChanged || !title->isNamingOpenSound())
        title->showNaming(false);
    if (numberChanged) {
        title->showNamingFolder(false);
        isChoosingForNew = false;
        // The cursor has gone to another track, and the next sound was not meant for that one.
        if (numberBefore && instrument.belongsToTrack())
            wanted = Shows::controls;
    }
    // An empty slot has nothing to change yet, so there is only a sound to choose. The list then stays open to
    // try others.
    isChoosingForNew = isChoosingForNew || instrument.isEmptySlot();
    if (const auto folder = title->folderToSaveIn();
        folder && folder->kind == SoundFolder::Kind::own && !instrument.presets().hasOwnFolder(folder->name))
        title->naming.saveInto(whereToSave, instrument.suggestName(whereToSave)); // It could not be made on the disk.
    const auto folderToSaveIn = title->folderToSaveIn();
    const auto showsSounds = wanted == Shows::sounds || isChoosingForNew || folderToSaveIn;
    if ((showsSounds || drawing.isOn() || numberChanged || songChanged) && instrument.knobs().choosing())
        instrument.knobs().done();
    if (showsSounds)
        instrument.setSolo(false); // Its button is out of view.
    if (numberChanged || soundChanged || songChanged || showsSounds)
        controls.letGo();
    controls.setVisible(!showsSounds);
    sounds.setVisible(showsSounds);
    title->refresh(showsSounds);
    if (showsSounds)
        sounds.refresh(folderToSaveIn);
    else
        controls.refresh();
}

void SynthPage::heardControlsMoved()
{
    title->followHeard(); // Also beside the list of sounds.
    if (controls.isVisible())
        controls.followHeard();
}

// The next sound that somebody picks, the name that they are typing or the wave that they draw is meant for this
// instrument.
bool SynthPage::keepsInstrument() const
{
    return sounds.isVisible() || title->isNaming() || drawing.hasBegun();
}

namespace {
void saySaved(Workspace& workspace, const juce::String& whereItIs)
{
    workspace.say("Saved " + whereItIs + ".");
}
} // namespace

void SynthPage::save()
{
    refresh();
    if (drawing.isWaiting())
        return;
    instrument.save([page = SafePointer<SynthPage>{this}, &space = workspace,
                     pressedFor = instrument.soundHere()](const OpenInstrument::SaveAnswer& answer) {
        if (answer.whereItIs.isNotEmpty())
            saySaved(space, answer.whereItIs);
        else if (answer.whyNot.isNotEmpty())
            space.say(answer.whyNot); // Also when somebody has closed this page meanwhile.
        if (page != nullptr)
            page->showSaved(answer, pressedFor);
    });
    refresh();
}

void SynthPage::showSaved(const OpenInstrument::SaveAnswer& answer,
                          const std::optional<OpenInstrument::SoundAt>& pressedFor)
{
    refresh();
    const auto here = instrument.soundHere();
    const auto isStillOpen = here && pressedFor && here->isSameSound(*pressedFor);
    if (answer.onlyWhenAsked && isStillOpen && !title->isNaming() && !drawing.hasBegun())
        startSavingAs(answer.onlyWhenAsked->folder, toText(answer.onlyWhenAsked->name), answer);
}

void SynthPage::startSavingAs(const SoundFolder& folder, const juce::String& suggestion,
                              const OpenInstrument::SaveAnswer& asked)
{
    const bool isFileGone = asked.onlyWhenAsked && asked.onlyWhenAsked->isFileGone;
    title->showNaming(true);
    title->naming.openForSaving(
        folder, suggestion,
        [this, whyAsked = asked.whyNot](const juce::String& chosen, const auto& toReplace) -> Status {
            if (!title->isNamingOpenSound())
                return Done{};
            const auto saved = instrument.saveAs(chosen, *title->folderToSaveIn(), toReplace);
            refresh();
            if (saved && whyAsked.isNotEmpty()) {
                workspace.takeBack(whyAsked); // It has its name now.
                instrument.whenSaved(
                    [&space = workspace](const juce::String& whereItIs) { saySaved(space, whereItIs); });
            }
            return saved;
        },
        isFileGone);
    refresh();
}

void SynthPage::startRenaming()
{
    refresh();
    const auto* sound = instrument.sound();
    const auto preset = instrument.preset();
    if (sound == nullptr || !preset || preset->isBuiltIn())
        return;
    title->showNamingFolder(false);
    title->showNaming(true);
    // The instrument can be called something else.
    title->naming.openForRenaming(toText(preset->sound->name), preset->folder,
                                  [this](const juce::String& chosen, const auto&) -> Status {
                                      if (!title->isNamingOpenSound())
                                          return Done{};
                                      const auto renamed = instrument.renamePreset(chosen);
                                      refresh();
                                      return renamed;
                                  });
}

void SynthPage::startNewFolder()
{
    if (title->isNamingFolder() && title->folderNaming.isForNewFolder())
        return title->folderNaming.takeKeyboard(); // With what somebody has typed so far.
    title->showNamingFolder(true);
    title->folderNaming.openForFolder(
        instrument.presets().suggestFolderName(), [this](const juce::String& chosen, auto) -> Status {
            const auto name = chosen.toStdString();
            if (const auto made = instrument.presets().own().makeFolder(name); !made)
                return made;
            sounds.choose({SoundFolder::Kind::own, folderNamed(name)});
            return Done{};
        });
}

void SynthPage::startRenamingFolder(const std::string& folder)
{
    title->showNamingFolder(true);
    title->folderNaming.openForRenamingFolder(folder, [this, folder](const juce::String& chosen, auto) -> Status {
        if (const auto renamed = instrument.renameFolder(folder, chosen); !renamed)
            return renamed;
        sounds.choose({SoundFolder::Kind::own, folderNamed(chosen.toStdString())});
        return Done{};
    });
}

// From one own folder to another a sound moves. Into the song and out of it goes a copy.
void SynthPage::dropSound(const OpenInstrument::AnySound& sound, const SoundFolder& folder)
{
    const auto* id = std::get_if<SoundId>(&sound);
    const auto* number = id != nullptr ? std::get_if<OwnPresetNumber>(id) : nullptr;
    if (number != nullptr && folder.kind == SoundFolder::Kind::own)
        return moveSound(*number, folder.name);
    const auto copied = instrument.copySound(sound, folder);
    refresh();
    if (!copied)
        return sounds.say(toText(copied.error().message));
    const auto& newName = copied.value();
    sounds.say(newName ? "Copied as " + toText(*newName) : "Copied to " + shortened(folder.shownName(), 14));
}

// Asks for another name when that folder has one with its name. Nothing is ever replaced.
void SynthPage::moveSound(OwnPresetNumber number, const std::string& folder)
{
    const auto& presets = instrument.presets();
    const auto sound = presets.numbered(number);
    if (!sound)
        return;
    const auto name = sound->sound->name;
    const auto move = [this, number, folder](const std::string& newName) {
        const auto moved = instrument.movePreset(number, {newName, folder});
        if (moved)
            sounds.say("Moved to " + shortened(shownFolderName(folder), 14));
        refresh();
        return moved;
    };
    if (!presets.problemWith({name, folder}) && presets.ownNumber({name, folder}) == 0) {
        if (const auto moved = move(name); !moved)
            sounds.say(toText(moved.error().message));
        return;
    }
    title->showNamingFolder(true);
    title->folderNaming.openForMoving(
        folder, presets.suggestName(*sound, {SoundFolder::Kind::own, folder}),
        [move](const juce::String& chosen, auto) -> Status { return move(chosen.toStdString()); });
}

void SynthPage::drawingBeganOrEnded()
{
    title->showNaming(false);
    if (drawing.isOn())
        title->namingWave.openBesideWork(
            idOfOwnWave(drawing.suggestName().toStdString()), [this](const juce::String& name, const auto& toReplace) {
                return drawing.save(name, toReplace ? std::get<OwnPresetNumber>(*toReplace) : 0);
            });
    refresh();
}

void SynthPage::resized()
{
    controls.setBounds(getLocalBounds());
    sounds.setBounds(getLocalBounds());
}

} // namespace iconsequence
