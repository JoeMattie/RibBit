#include "SynthPage.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int titleGap = 4;
constexpr int gapBetweenGroups = 14;
constexpr int saveWidth = 84;
constexpr int drumWidth = 88;
constexpr int holdWidth = 124;

class DrumButton final : public juce::ToggleButton {
public:
    using juce::ToggleButton::ToggleButton;

    std::function<void()> onPress;
    std::function<void()> onRelease;

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (onPress)
            onPress();
        juce::ToggleButton::mouseDown(event);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        juce::ToggleButton::mouseUp(event);
        if (onRelease)
            onRelease();
    }
};
} // namespace

class SynthPage::TitleRow final : public juce::Component {
public:
    TitleRow(OpenInstrument& openInstrument, AppContext& context, NotePreview& notePreview,
             const WaveDrawing& waveDrawing)
        : naming(openInstrument.presets(), NameEntry::Names::sounds),
          folderNaming(openInstrument.presets(), NameEntry::Names::folders),
          namingWave(openInstrument.waves(), NameEntry::Names::sounds),
          instrument(openInstrument),
          drawing(waveDrawing),
          picker(openInstrument, context),
          hold(notePreview)
    {
        setTitle("Sound");
        const auto step = [this, &notePreview](int direction) {
            instrument.loadNext(direction);
            notePreview.hearChosenPreset();
        };
        previous.onClick = [step] { step(-1); };
        next.onClick = [step] { step(1); };
        drum.onPress = [this] { drumSound = instrument.soundHere(); };
        drum.onRelease = [this] { drumSound.reset(); };
        drum.onClick = [this] {
            const auto sound = std::exchange(drumSound, std::nullopt);
            if (sound && !instrument.isStillOn(sound)) {
                drum.setToggleState(instrument.isDrum(), juce::dontSendNotification);
                return;
            }
            instrument.setDrum(drum.getToggleState());
            drum.setToggleState(instrument.isDrum(), juce::dontSendNotification); // It can be refused.
        };
        saveAs.setTooltip("Keeps this sound as a preset of your own, for this song and others");
        drum.setTooltip("Marks this sound as a drum. It changes nothing you hear: transposing leaves drums alone.");
        naming.onClose = [this] {
            showNaming(false);
            onNamingEnd();
        };
        folderNaming.onClose = [this] {
            showNamingFolder(false);
            naming.takeKeyboard();
        };

        for (auto* component :
             std::initializer_list<juce::Component*>{&picker, &previous, &name, &next, &saveAs, &drum, &hold})
            addAndMakeVisible(component);
        addChildComponent(naming);
        addChildComponent(folderNaming);
        addChildComponent(namingWave);
    }

    void refresh(bool listIsOpen)
    {
        const auto* sound = instrument.sound();
        picker.refresh();
        const auto isChanged = instrument.differsFromPreset();
        name.showName(sound == nullptr ? "Choose a sound" : instrument.shownName() + (isChanged ? " (changed)" : ""));
        name.setToggleState(listIsOpen, juce::dontSendNotification);
        name.setTooltip(listIsOpen ? "Shows the controls again" : "Shows all sounds to choose from");
        saveAs.setEnabled(sound != nullptr);
        drum.setEnabled(sound != nullptr);
        drum.setToggleState(instrument.isDrum(), juce::dontSendNotification);
        hold.setEnabled(sound != nullptr);
        namingWave.setReady(drawing.hasWave());
    }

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

    void ownPresetsChanged()
    {
        if (soundToName)
            naming.ownPresetsChanged();
        if (isNamingFolder())
            folderNaming.ownPresetsChanged();
        if (drawing.isOn())
            namingWave.ownPresetsChanged();
    }

    bool isNaming() const { return soundToName || isNamingFolder(); }
    // False once another sound was chosen. The name that is being typed was not meant for that one.
    bool isNamingOpenSound() const { return soundToName && soundToName == openSound(); }
    // While a sound is being saved.
    std::optional<std::string> folderToSaveIn() const { return soundToName ? naming.folderToSaveIn() : std::nullopt; }

    void resized() override
    {
        auto area = getLocalBounds();
        const auto place = [&area](juce::Component& component, int width, int gapAfter) {
            component.setBounds(area.removeFromLeft(width));
            area.removeFromLeft(gapAfter);
        };
        place(picker, InstrumentPicker::width, gapBetweenGroups);
        naming.setBounds(area);
        folderNaming.setBounds(area);

        const auto placeLast = [&area](juce::Component& component, int width, int gapBefore) {
            component.setBounds(area.removeFromRight(width));
            area.removeFromRight(gapBefore);
        };
        placeLast(hold, holdWidth, look::size::gap);
        namingWave.setBounds(area);
        placeLast(drum, drumWidth, gapBetweenGroups);
        placeLast(saveAs, saveWidth, look::size::gap);
        place(previous, look::size::touchTarget, titleGap);
        next.setBounds(area.removeFromRight(look::size::touchTarget));
        area.removeFromRight(titleGap);
        name.setBounds(area);
    }

    std::function<void()> onNamingEnd;
    // Tapped by the page's user, handled by the page.
    SoundNameButton name;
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
        folderNaming.setVisible(isNamingFolder());
        naming.setVisible(soundToName && !isNamingFolder());
        namingWave.setVisible(!isNaming() && drawing.isOn());
        for (auto* component : std::initializer_list<juce::Component*>{&previous, &name, &next, &saveAs, &drum})
            component->setVisible(!isNaming() && !drawing.isOn());
        hold.setVisible(!isNaming()); // One wants to hear what one draws.
    }

    OpenInstrument& instrument;
    const WaveDrawing& drawing;
    std::optional<NamedSound> soundToName;
    bool showsFolderNaming = false;
    std::optional<OpenInstrument::SoundAt> drumSound;
    InstrumentPicker picker;
    ArrowButton previous{"Previous sound", ArrowButton::Points::left};
    ArrowButton next{"Next sound", ArrowButton::Points::right};
    DrumButton drum{"Drum"};
    HoldToHearButton hold;
};

SynthPage::SynthPage(AppContext& context, OpenInstrument& openInstrument, Shows showsFirst)
    : instrument(openInstrument),
      workspace(context.workspace),
      songChanges(context.songChanges),
      preview(context),
      drawing(context, openInstrument),
      controls(openInstrument, preview, drawing),
      sounds(openInstrument, preview),
      title(std::make_unique<TitleRow>(openInstrument, context, preview, drawing)),
      wanted(showsFirst)
{
    setTitle("Edit instrument");
    title->name.onClick = [this] { show(sounds.isVisible() ? Shows::controls : Shows::sounds); };
    title->saveAs.onClick = [this] { startSavingAs(); };
    sounds.onDone = [this] { show(Shows::controls); };
    sounds.onRename = [this] { startRenaming(); };
    sounds.onNewFolder = [this] { startNewFolder(); };
    sounds.onRenameFolder = [this](const std::string& folder) { startRenamingFolder(folder); };
    sounds.onMove = [this](OwnPresetNumber sound, const std::string& folder) { moveSound(sound, folder); };
    sounds.onSaveInto = [this](const std::string& folder) {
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
    drawing.onBeginOrEnd = [] {};
    drawing.cancel();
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
    const auto wasDrawing = drawing.isOn();
    drawing.cancel();
    return wasDrawing;
}

void SynthPage::show(Shows view)
{
    wanted = view;
    isChoosingForNew = false;
    title->showNamingFolder(false);
    refresh();
}

void SynthPage::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &instrument.presets().own().changes)
        title->ownPresetsChanged();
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
    if (const auto folder = title->folderToSaveIn(); folder && !instrument.presets().hasOwnFolder(*folder)) {
        const auto usual = instrument.presets().usualFolder(); // The other one could not be made on the disk.
        title->naming.saveInto(usual, instrument.suggestName(usual));
    }
    const auto folderToSaveIn = title->folderToSaveIn();
    const auto showsSounds = wanted == Shows::sounds || isChoosingForNew || folderToSaveIn;
    if (numberChanged || soundChanged || showsSounds)
        controls.letGo();
    controls.setVisible(!showsSounds);
    sounds.setVisible(showsSounds);
    title->refresh(showsSounds);
    if (showsSounds)
        sounds.refresh(folderToSaveIn);
    else
        controls.refresh();
}

// The next sound that somebody picks, the name that they are typing or the wave that they draw is meant for this
// instrument.
bool SynthPage::keepsInstrument() const
{
    return sounds.isVisible() || title->isNaming() || drawing.isOn();
}

void SynthPage::startSavingAs()
{
    refresh();
    if (instrument.sound() == nullptr)
        return;
    title->showNaming(true);
    const auto folder = instrument.folderToSaveIn();
    title->naming.openForSaving(
        folder, instrument.suggestName(folder), [this](const juce::String& chosen, auto toReplace) -> Status {
            if (!title->isNamingOpenSound())
                return Done{};
            const auto saved = instrument.saveAs(chosen, *title->folderToSaveIn(), toReplace);
            refresh();
            return saved;
        });
    refresh();
}

void SynthPage::startRenaming()
{
    refresh();
    const auto* sound = instrument.sound();
    const auto preset = instrument.preset();
    if (sound == nullptr || !preset || !preset->isOwn)
        return;
    title->showNaming(true);
    // The instrument can be called something else.
    title->naming.openForRenaming(preset->id(), [this](const juce::String& chosen, auto) -> Status {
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
            sounds.say(shortened(toText(newName), 20) + " is now in " + shortened(shownFolderName(folder), 20) + ".");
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
        folder, presets.suggestName(*sound, folder),
        [move](const juce::String& chosen, auto) -> Status { return move(chosen.toStdString()); });
}

void SynthPage::drawingBeganOrEnded()
{
    title->showNaming(false);
    if (drawing.isOn())
        title->namingWave.openBesideWork(
            idOfOwnWave(drawing.suggestName().toStdString()),
            [this](const juce::String& name, auto toReplace) { return drawing.save(name, toReplace); });
    refresh();
}

void SynthPage::resized()
{
    controls.setBounds(getLocalBounds());
    sounds.setBounds(getLocalBounds());
}

} // namespace iconsequence
