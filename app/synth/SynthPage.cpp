#include "SynthPage.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int titleGap = 4;
constexpr int gapBetweenGroups = 14;
constexpr int saveWidth = 84;
constexpr int drumWidth = 88;
constexpr int arpWidth = 66;
constexpr int holdWidth = 124;

// Switches something for the whole sound. It counts only for the sound that was open when the press began.
class SoundSwitch final : public juce::ToggleButton {
public:
    using IsOn = bool (OpenInstrument::*)() const;
    using Switch = void (OpenInstrument::*)(bool);

    SoundSwitch(const juce::String& name, OpenInstrument& openInstrument, IsOn askIt, Switch switchIt)
        : juce::ToggleButton(name), instrument(openInstrument), isOn(askIt), setOn(switchIt)
    {
    }

    void refresh()
    {
        setEnabled(instrument.sound() != nullptr);
        setToggleState((instrument.*isOn)(), juce::dontSendNotification);
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        pressedOn = instrument.soundHere();
        juce::ToggleButton::mouseDown(event);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        juce::ToggleButton::mouseUp(event);
        pressedOn.reset();
    }

    void clicked() override
    {
        const auto sound = std::exchange(pressedOn, std::nullopt);
        if (!sound || instrument.isStillOn(sound))
            (instrument.*setOn)(getToggleState());
        refresh(); // It can be refused.
    }

private:
    OpenInstrument& instrument;
    IsOn isOn;
    Switch setOn;
    std::optional<OpenInstrument::SoundAt> pressedOn; // Not for a key or a screen reader.
};
} // namespace

class SynthPage::TitleRow final : public juce::Component {
public:
    TitleRow(OpenInstrument& openInstrument, AppContext& context, NotePreview& notePreview)
        : naming(openInstrument.presets()),
          instrument(openInstrument),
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
        saveAs.setTooltip("Keeps this sound as a preset of your own, for this song and others");
        drum.setTooltip("Marks this sound as a drum. It changes nothing you hear: transposing leaves drums alone.");
        arp.setTooltip(toText(controlInfo(Control::arpeggio).explanation));
        naming.onClose = [this] { showNaming(false); };

        for (auto* component :
             std::initializer_list<juce::Component*>{&picker, &previous, &name, &next, &saveAs, &drum, &arp, &hold})
            addAndMakeVisible(component);
        addChildComponent(naming);
    }

    void refresh(bool listIsOpen)
    {
        const auto* sound = instrument.sound();
        if (naming.isVisible() && !isNamingOpenSound())
            showNaming(false);
        picker.refresh();
        const auto isChanged = instrument.differsFromPreset();
        name.showName(sound == nullptr ? "Choose a sound" : instrument.shownName() + (isChanged ? " (changed)" : ""));
        name.setToggleState(listIsOpen, juce::dontSendNotification);
        name.setTooltip(listIsOpen ? "Shows the controls again" : "Shows all sounds to choose from");
        saveAs.setEnabled(sound != nullptr);
        drum.refresh();
        arp.refresh();
        const auto isInNote = instrument.isInNote(controlInfo(Control::arpeggio));
        if (std::exchange(arpIsInNote, isInNote) != isInNote)
            repaint(); // The ring around it.
        hold.setEnabled(sound != nullptr);
    }

    void showNaming(bool isNaming)
    {
        soundToName = isNaming ? openSound() : std::nullopt;
        naming.setVisible(isNaming);
        for (auto* component :
             std::initializer_list<juce::Component*>{&previous, &name, &next, &saveAs, &drum, &arp, &hold})
            component->setVisible(!isNaming);
    }

    void ownPresetsChanged()
    {
        if (naming.isVisible())
            naming.ownPresetsChanged();
    }

    // False once another sound was chosen. The name that is being typed was not meant for that one.
    bool isNamingOpenSound() const { return soundToName && soundToName == openSound(); }

    void resized() override
    {
        auto area = getLocalBounds();
        const auto place = [&area](juce::Component& component, int width, int gapAfter) {
            component.setBounds(area.removeFromLeft(width));
            area.removeFromLeft(gapAfter);
        };
        place(picker, InstrumentPicker::width, gapBetweenGroups);
        naming.setBounds(area);

        const auto placeLast = [&area](juce::Component& component, int width, int gapBefore) {
            component.setBounds(area.removeFromRight(width));
            area.removeFromRight(gapBefore);
        };
        placeLast(hold, holdWidth, look::size::gap);
        placeLast(arp, arpWidth, look::size::gap);
        placeLast(drum, drumWidth, gapBetweenGroups);
        placeLast(saveAs, saveWidth, look::size::gap);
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

    // Tapped by the page's user, handled by the page.
    SoundNameButton name;
    juce::TextButton saveAs{"Save as"};
    NameEntry naming;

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

    OpenInstrument& instrument;
    std::optional<NamedSound> soundToName;
    InstrumentPicker picker;
    ArrowButton previous{"Previous sound", ArrowButton::Points::left};
    ArrowButton next{"Next sound", ArrowButton::Points::right};
    SoundSwitch drum{"Drum", instrument, &OpenInstrument::isDrum, &OpenInstrument::setDrum};
    SoundSwitch arp{"Arp", instrument, &OpenInstrument::isArpeggiatorOn, &OpenInstrument::setArpeggiator};
    bool arpIsInNote = false;
    HoldToHearButton hold;
};

SynthPage::SynthPage(AppContext& context, OpenInstrument& openInstrument, Shows showsFirst)
    : instrument(openInstrument),
      workspace(context.workspace),
      songChanges(context.songChanges),
      preview(context),
      controls(openInstrument, preview),
      sounds(openInstrument, preview),
      title(std::make_unique<TitleRow>(openInstrument, context, preview)),
      wanted(showsFirst)
{
    setTitle("Edit instrument");
    title->name.onClick = [this] { show(sounds.isVisible() ? Shows::controls : Shows::sounds); };
    title->saveAs.onClick = [this] { startSavingAs(); };
    sounds.onDone = [this] { show(Shows::controls); };
    sounds.onRename = [this] { startRenaming(); };
    addChildComponent(controls);
    addChildComponent(sounds);

    songChanges.addChangeListener(this);
    instrument.presets().own().changes.addChangeListener(this);
    workspace.addListener(this);
    refresh();
}

SynthPage::~SynthPage()
{
    workspace.removeListener(this);
    instrument.presets().own().changes.removeChangeListener(this);
    songChanges.removeChangeListener(this);
}

juce::Component& SynthPage::titleRow()
{
    return *title;
}

void SynthPage::show(Shows view)
{
    wanted = view;
    isChoosingForNew = false;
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
    const auto number = instrument.number();
    const auto* sound = instrument.sound();
    const auto identity = sound != nullptr ? std::optional{sound->sound} : std::nullopt;
    const auto numberBefore = std::exchange(numberOnPage, number);
    const auto numberChanged = numberBefore != number;
    const auto soundChanged = std::exchange(soundOnPage, identity) != identity;
    if (numberChanged) {
        title->showNaming(false);
        isChoosingForNew = false;
        // The cursor has gone to another track, and the next sound was not meant for that one.
        if (numberBefore && instrument.belongsToTrack())
            wanted = Shows::controls;
    }
    // An empty slot has nothing to change yet, so there is only a sound to choose. The list then stays open to
    // try others.
    isChoosingForNew = isChoosingForNew || instrument.isEmptySlot();
    const auto showsSounds = wanted == Shows::sounds || isChoosingForNew;
    if (numberChanged || soundChanged || showsSounds)
        controls.letGo();
    controls.setVisible(!showsSounds);
    sounds.setVisible(showsSounds);
    title->refresh(showsSounds);
    if (showsSounds)
        sounds.refresh();
    else
        controls.refresh();
}

// The next sound that somebody picks, or the name that they are typing, is meant for this instrument.
bool SynthPage::keepsInstrument() const
{
    return sounds.isVisible() || title->naming.isVisible();
}

void SynthPage::startSavingAs()
{
    refresh();
    const auto* sound = instrument.sound();
    if (sound == nullptr)
        return;
    title->showNaming(true);
    const auto preset = instrument.preset();
    const auto suggestion =
        preset && preset->isOwn ? toText(preset->sound->name) : instrument.presets().suggestName(sound->name);
    title->naming.openForSaving(suggestion, [this](const juce::String& chosen, const auto& toReplace) -> Status {
        if (!title->isNamingOpenSound())
            return Done{};
        const auto saved = instrument.saveAs(chosen, toReplace);
        refresh();
        return saved;
    });
}

void SynthPage::startRenaming()
{
    refresh();
    const auto* sound = instrument.sound();
    const auto preset = instrument.preset();
    if (sound == nullptr || !preset || !preset->isOwn)
        return;
    title->showNaming(true);
    const auto name = toText(preset->sound->name); // The instrument can be called something else.
    title->naming.openForRenaming(name, [this](const juce::String& chosen, const auto&) -> Status {
        if (!title->isNamingOpenSound())
            return Done{};
        const auto renamed = instrument.renamePreset(chosen);
        refresh();
        return renamed;
    });
}

void SynthPage::resized()
{
    controls.setBounds(getLocalBounds());
    sounds.setBounds(getLocalBounds());
}

} // namespace iconsequence
