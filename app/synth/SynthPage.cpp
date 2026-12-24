#include "SynthPage.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int titleGap = 4;
constexpr int gapBetweenGroups = 16;
constexpr int saveWidth = 84;
constexpr int drumWidth = 88;
constexpr int holdWidth = 124;
} // namespace

class SynthPage::TitleRow final : public juce::Component {
public:
    TitleRow(OpenInstrument& openInstrument, NotePreview& notePreview)
        : naming(openInstrument.presets()), instrument(openInstrument), picker(openInstrument), hold(notePreview)
    {
        setTitle("Sound");
        const auto step = [this, &notePreview](int direction) {
            instrument.loadNext(direction);
            notePreview.hearChosenSound();
        };
        previous.onClick = [step] { step(-1); };
        next.onClick = [step] { step(1); };
        drum.onClick = [this] { instrument.setDrum(drum.getToggleState()); };
        saveAs.setTooltip("Keeps this sound as a preset of your own, for this song and others");
        drum.setTooltip("Marks this sound as a drum. It changes nothing you hear: transposing leaves drums alone.");
        naming.onClose = [this] { showNaming(false); };

        for (auto* component :
             std::initializer_list<juce::Component*>{&picker, &previous, &name, &next, &saveAs, &drum, &hold})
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
        name.showName(sound == nullptr ? "Choose a sound" : toText(sound->name) + (isChanged ? " (changed)" : ""));
        name.setToggleState(listIsOpen, juce::dontSendNotification);
        name.setTooltip(listIsOpen ? "Shows the controls again" : "Shows all sounds to choose from");
        saveAs.setEnabled(sound != nullptr);
        drum.setEnabled(sound != nullptr);
        drum.setToggleState(instrument.isDrum(), juce::dontSendNotification);
        hold.setEnabled(sound != nullptr);
    }

    void showNaming(bool isNaming)
    {
        soundToName = isNaming ? openSound() : std::nullopt;
        naming.setVisible(isNaming);
        for (auto* component : std::initializer_list<juce::Component*>{&previous, &name, &next, &saveAs, &drum, &hold})
            component->setVisible(!isNaming);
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
        placeLast(drum, drumWidth, gapBetweenGroups);
        placeLast(saveAs, saveWidth, look::size::gap);
        place(previous, look::size::touchTarget, titleGap);
        next.setBounds(area.removeFromRight(look::size::touchTarget));
        area.removeFromRight(titleGap);
        name.setBounds(area);
    }

    // Tapped by the page's user, handled by the page.
    SoundNameButton name;
    juce::TextButton saveAs{"Save as"};
    NameEntry naming;

private:
    // Two sounds may have the same name.
    using NamedSound = std::pair<Identity, std::string>;

    std::optional<NamedSound> openSound() const
    {
        const auto* sound = instrument.sound();
        return sound != nullptr ? std::optional{NamedSound{sound->sound, sound->name}} : std::nullopt;
    }

    OpenInstrument& instrument;
    std::optional<NamedSound> soundToName;
    InstrumentPicker picker;
    ArrowButton previous{"Previous sound", ArrowButton::Points::left};
    ArrowButton next{"Next sound", ArrowButton::Points::right};
    juce::ToggleButton drum{"Drum"};
    HoldToHearButton hold;
};

SynthPage::SynthPage(AppContext& context, OpenInstrument& openInstrument, Shows showsFirst)
    : instrument(openInstrument),
      workspace(context.workspace),
      songChanges(context.songChanges),
      preview(context),
      controls(openInstrument),
      sounds(openInstrument, preview),
      title(std::make_unique<TitleRow>(openInstrument, preview)),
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
    workspace.addListener(this);
    refresh();
}

SynthPage::~SynthPage()
{
    workspace.removeListener(this);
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

void SynthPage::refresh()
{
    instrument.followSong();
    const auto number = instrument.number();
    const auto* openSound = instrument.sound();
    const auto soundNow = openSound == nullptr ? std::optional<Identity>{}
                                               : std::optional<Identity>{openSound->sound};
    const auto numberChanged = std::exchange(numberOnPage, number) != number;
    const auto soundChanged = std::exchange(soundOnPage, soundNow) != soundNow;
    if (numberChanged) {
        controls.letGo();
        title->showNaming(false);
        isChoosingForNew = false;
    } else if (soundChanged) {
        controls.letGo();
    }
    // An empty slot has nothing to change yet, so there is only a sound to choose. The list then stays open to
    // try others.
    isChoosingForNew = isChoosingForNew || instrument.isEmptySlot();
    const auto showsSounds = wanted == Shows::sounds || isChoosingForNew;
    if (showsSounds)
        controls.letGo();
    controls.setVisible(!showsSounds);
    sounds.setVisible(showsSounds);
    title->refresh(showsSounds);
    if (showsSounds)
        sounds.refresh();
    else
        controls.refresh();
}

void SynthPage::startSavingAs()
{
    refresh();
    const auto* sound = instrument.sound();
    if (sound == nullptr)
        return;
    title->showNaming(true);
    const auto name = sound->name;
    const auto preset = instrument.preset();
    const auto suggestion = preset && preset->isOwn ? toText(sound->name) : instrument.presets().suggestName(name);
    title->naming.openForSaving(suggestion, [this](const juce::String& chosen) -> Status {
        if (!title->isNamingOpenSound())
            return Done{};
        const auto saved = instrument.saveAs(chosen);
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
    const auto name = toText(sound->name);
    title->naming.openForRenaming(name, [this](const juce::String& chosen) -> Status {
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
