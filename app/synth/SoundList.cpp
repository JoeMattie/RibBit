#include "SoundList.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr auto howToMove = "\nDrag it onto one of your folders to move it there, or onto This song to copy it";
constexpr auto howToCopy = "\nDrag it onto one of your folders to copy it there";
} // namespace

class SoundList::FolderButton final : public juce::TextButton {
public:
    FolderButton(SoundList& list, SoundFolder folderToOpen)
        : TextButton(folderToOpen.shownName()), folder(std::move(folderToOpen))
    {
        setTooltip("Shows the sounds in " + folder.shownName()); // A long name does not fit on the button.
        onClick = [this, &list] {
            if (!list.folders->isScrolling())
                list.choose(folder);
        };
    }

    void setTarget(bool isUnderSound)
    {
        if (std::exchange(isTarget, isUnderSound) != isUnderSound)
            repaint();
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isDown) override
    {
        TextButton::paintButton(g, isHovered, isDown);
        if (!isTarget)
            return;
        constexpr float edge = 2.0f;
        g.setColour(look::colour::active);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(edge / 2), look::size::corner, edge);
    }

    const SoundFolder folder;

private:
    bool isTarget = false;
};

namespace {
class PreviewButton : public juce::TextButton, private juce::Timer {
public:
    explicit PreviewButton(NotePreview& player, const juce::String& name = {}) : TextButton(name), preview(player) {}
    ~PreviewButton() override { end(); }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (finger || !isEnabled() || !event.mods.isLeftButtonDown() || event.mods.isPopupMenu())
            return;
        TextButton::mouseDown(event);
        finger = event.source;
        press = begin();
        escape.pressed();
        startTimerHz(10);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        if (finger != event.source)
            return;
        if (!getLocalBounds().contains(event.getPosition()))
            return cancel();
        SafePointer<PreviewButton> alive{this};
        TextButton::mouseUp(event);
        if (alive != nullptr)
            end();
    }

    void visibilityChanged() override
    {
        TextButton::visibilityChanged();
        if (!isVisible())
            cancel();
    }

    void enablementChanged() override
    {
        TextButton::enablementChanged();
        if (!isEnabled())
            cancel();
    }

protected:
    std::function<Press()> begin;

    // An accessibility click has no pointer press and still needs a short note.
    bool end()
    {
        if (!finger)
            return false;
        stopTimer();
        escape.released();
        finger.reset();
        preview.releasePreset(std::exchange(press, Press::none));
        return true;
    }

private:
    void cancel()
    {
        if (end())
            setState(buttonNormal);
    }

    void timerCallback() override
    {
        if (!finger->isDragging() || !isShowing() ||
            (finger->isMouse() && !juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown()))
            cancel();
    }

    NotePreview& preview;
    Press press = Press::none;
    std::optional<juce::MouseInputSource> finger;
    EscapeWhileHeld escape{*this, [this] { cancel(); }};
};
} // namespace

class SoundList::SoundButton final : public PreviewButton {
public:
    SoundButton(SoundList& list, const PresetList::Entry& entry)
        : PreviewButton(list.preview, toText(entry.sound->name)), which(whichIs(entry)), sound(*entry.sound)
    {
        begin = [this, &list] {
            return list.preview.holdPreset(std::cref(sound), list.instrument.hasAlready(sound, which.first));
        };
        // A long name does not fit on the button.
        setTooltip(toText(entry.isBuiltIn() ? entry.purpose : sound.name) +
                   (entry.isBuiltIn() ? "" : (entry.isOwn() ? howToMove : howToCopy)));
        onClick = [this, &list] {
            if (list.sounds->isScrolling() || list.drag.takesRelease())
                return;
            // Copies first, because the button may be gone once the list follows the change.
            const auto wanted = sound;
            const auto from = which.first;
            auto& owner = list;
            const auto isChosenAgain = owner.instrument.hasAlready(wanted, from);
            const auto isOtherInHand = std::exchange(owner.wasFolderPressed, false);
            const bool wasPointerPress = end();
            owner.instrument.load(wanted, from);
            if (!wasPointerPress)
                owner.preview.hearChosenPreset(isChosenAgain);
            if (isOtherInHand)
                owner.refresh();
        };
    }

    bool isBuiltIn() const { return which.first == SoundId{}; }
    bool shows(const PresetList::Entry& entry) const { return sound == *entry.sound && which == whichIs(entry); }

    const WhichSound which;

private:
    const Instrument sound;
};

// One line under In use. It keeps no sound itself, because that of its instrument can change at any time.
class SoundList::InstrumentButton final : public PreviewButton {
public:
    InstrumentButton(SoundList& list, InstrumentNumber itsNumber)
        : PreviewButton(list.preview), number(itsNumber)
    {
        begin = [this, &list] { return list.preview.holdPreset(number, list.instrument.hasSoundOf(number)); };
        onClick = [this, &list] {
            if (list.instruments->isScrolling() || list.dragInUse.takesRelease())
                return;
            const auto isChosenAgain = list.instrument.hasSoundOf(number);
            auto& player = list.preview;
            const bool wasPointerPress = end();
            list.instrument.loadFrom(number);
            if (!wasPointerPress)
                player.hearChosenPreset(isChosenAgain);
        };
    }

    void showName(const juce::String& name)
    {
        const auto shownNumber = juce::String(number.value());
        setButtonText(shownNumber + " " + name);
        setTitle("Instrument " + shownNumber + ": " + name);
        // A long name does not fit on the button.
        setTooltip("The sound of instrument " + shownNumber + ", " + name + howToCopy);
    }

    const InstrumentNumber number;
};

SoundList::SoundList(OpenInstrument& openInstrument, NotePreview& notePreview)
    : instrument(openInstrument),
      preview(notePreview),
      side({.noun = openInstrument.presets().noun(),
            .done = "Edit",
            .whereDoneLeads = "Goes back to the controls of this sound",
            .afterDelete = "Instruments that use it keep it.",
            .afterDeleteFolder = "Instruments that use them keep them."}),
      folders(std::make_unique<Shelf>()),
      sounds(std::make_unique<Shelf>()),
      instruments(std::make_unique<Shelf>()),
      drag(sounds->view(), folders->view(),
           {.entryOn = [this](const juce::MouseEvent& press) -> std::optional<SoundDrag::Entry> {
                const auto* button = dynamic_cast<const SoundButton*>(press.eventComponent);
                if (button == nullptr || button->isBuiltIn() || isSaving)
                    return std::nullopt;
                return SoundDrag::Entry{button->which.first, button->getButtonText()};
            },
            .targetAt = [this](juce::Point<int> place) { return targetAt(place); },
            .areaAt = [this](juce::Point<int> place) { return folders->areaAt(place); }}),
      dragInUse(instruments->view(), folders->view(),
                {.entryOn = [this](const juce::MouseEvent& press) -> std::optional<SoundDrag::Entry> {
                     const auto* button = dynamic_cast<const InstrumentButton*>(press.eventComponent);
                     if (button == nullptr || isSaving)
                         return std::nullopt;
                     return SoundDrag::Entry{button->number, button->getButtonText()};
                 },
                 .targetAt = [this](juce::Point<int> place) { return targetAt(place); },
                 .areaAt = [this](juce::Point<int> place) { return folders->areaAt(place); }})
{
    setTitle("Sounds");
    side.inHand = [this] { return inHand(); };
    side.onDone = [this] { onDone(); };
    side.onNewFolder = [this] { onNewFolder(); };
    side.onRename = [this] { onRename(); };
    side.onRenameFolder = [this](const std::string& folder) { onRenameFolder(folder); };
    side.onDelete = [this](const ListSide::Owned& owned) { return deleteOwned(owned); };
    for (auto* sound : {&drag, &dragInUse}) {
        sound->changed = [this] { showTarget(); };
        sound->dropped = [this](const auto& what, const SoundFolder& folder) { onDrop(what, folder); };
    }

    addAndMakeVisible(*folders);
    addAndMakeVisible(*sounds);
    addChildComponent(*instruments);
    addAndMakeVisible(side);
    folders->setWords("FOLDERS", {});
}

SoundList::WhichSound SoundList::whichIs(const PresetList::Entry& entry)
{
    return {entry.id, entry.isBuiltIn() ? entry.sound->name : std::string{}};
}

void SoundList::refresh(const std::optional<SoundFolder>& folderToSaveIn)
{
    const auto wasSaving = std::exchange(isSaving, folderToSaveIn.has_value());
    const auto preset = instrument.preset();
    const auto inUse = preset ? std::optional{whichIs(*preset)} : std::nullopt;
    const SoundFolder ofTheSong{SoundFolder::Kind::song};
    if (isSaving)
        chosen = *folderToSaveIn;
    else if (!instrument.isEmptySlot() && (wasSaving || !shown || (inUse != lastInUse && shown != ofTheSong)))
        chosen = preset ? preset->folder : (instrument.hasStartingSound() ? SoundFolder{} : ofTheSong);
    if (isSaving || inUse != lastInUse)
        wasFolderPressed = false;
    showFolders();
    showInstruments();
    showSounds(inUse);
    const auto instrumentNow = (instrument.isEmptySlot() ? "Sound for new instrument " : "Sound for instrument ") +
                               juce::String(instrument.number().value());
    side.refresh(isSaving ? juce::String{"Choose a folder for the sound"} : instrumentNow, isSaving,
                 !instrument.isEmptySlot());
}

void SoundList::resized()
{
    auto area = getLocalBounds();
    side.setBounds(area.removeFromRight(Shelf::sideWidth));
    area.removeFromRight(2 * look::size::gap);
    folders->setBounds(area.removeFromLeft(Shelf::foldersWidth));
    area.removeFromLeft(Shelf::gapBetweenShelves);
    if (instruments->isVisible()) {
        instruments->setBounds(area.removeFromLeft((area.getWidth() - Shelf::gapBetweenShelves) / 2));
        area.removeFromLeft(Shelf::gapBetweenShelves);
    }
    sounds->setBounds(area);
}

void SoundList::choose(SoundFolder folder)
{
    if (isSaving)
        return onSaveInto(folder);
    chosen = std::move(folder);
    wasFolderPressed = true;
    refresh();
}

std::optional<SoundFolder> SoundList::openOwnFolder() const
{
    return chosen.kind == SoundFolder::Kind::own ? std::optional{chosen} : std::nullopt;
}

juce::String SoundList::headingOf(const SoundFolder& folder, size_t count)
{
    const auto name = folder.kind == SoundFolder::Kind::song       ? juce::String{"SAVED"}
                      : folder.kind == SoundFolder::Kind::defaults ? folder.shownName().toUpperCase()
                                                                   : folder.shownName();
    return name + ", " + juce::String(count) + (count == 1 ? " SOUND" : " SOUNDS");
}

void SoundList::showFolders()
{
    const auto all = instrument.presets().folders();
    if (std::ranges::find(all, chosen) == all.end())
        chosen = SoundFolder{};
    const auto folderOn = [](const auto& button) { return static_cast<const FolderButton&>(*button).folder; };
    if (!std::ranges::equal(folders->all(), all, {}, folderOn)) {
        Shelf::Buttons buttons;
        for (const auto& folder : all)
            buttons.push_back(std::make_unique<FolderButton>(*this, folder));
        folders->fill(std::move(buttons));
    }
    for (const auto& button : folders->all()) {
        button->setToggleState(folderOn(button) == chosen, juce::dontSendNotification);
        button->setEnabled(!isSaving || folderOn(button).kind != SoundFolder::Kind::defaults);
    }
    if (chosen != shown)
        folders->showChosen();
    showTarget();
}

std::optional<SoundFolder> SoundList::targetAt(juce::Point<int> place) const
{
    const auto* button = static_cast<const FolderButton*>(folders->buttonAt(place));
    if (button == nullptr || button->folder.kind == SoundFolder::Kind::defaults || button->folder == chosen)
        return std::nullopt;
    return button->folder;
}

// Where the sound goes that the mouse is dragging.
void SoundList::showTarget()
{
    for (const auto& button : folders->all()) {
        auto& target = static_cast<FolderButton&>(*button);
        target.setTarget(drag.target() == target.folder || dragInUse.target() == target.folder);
    }
}

void SoundList::showInstruments()
{
    const auto isOfTheSong = chosen.kind == SoundFolder::Kind::song;
    if (instruments->isVisible() != isOfTheSong) {
        instruments->setVisible(isOfTheSong);
        resized();
    }
    if (!isOfTheSong)
        return;
    const auto count = instrument.instrumentCount();
    if (static_cast<int>(instruments->all().size()) != count) {
        Shelf::Buttons buttons;
        for (int number = InstrumentNumber::lowest; number <= count; ++number)
            buttons.push_back(std::make_unique<InstrumentButton>(*this, InstrumentNumber{number}));
        instruments->fill(std::move(buttons));
    }
    instruments->setWords("IN USE", "This song has no instruments yet.");
    auto isOtherInstrument = chosen != shown;
    for (const auto& button : instruments->all()) {
        auto& line = static_cast<InstrumentButton&>(*button);
        const auto isOpen = line.number == instrument.number();
        isOtherInstrument = isOtherInstrument || (isOpen && !line.getToggleState());
        line.showName(instrument.nameOf(line.number.value()));
        line.setToggleState(isOpen, juce::dontSendNotification);
        line.setEnabled(!isSaving);
    }
    if (isOtherInstrument)
        instruments->showChosen();
}

void SoundList::showSounds(const std::optional<WhichSound>& inUse)
{
    const auto entries = instrument.presets().soundsIn(chosen);
    const auto isShown = [](const auto& button, const PresetList::Entry& entry) {
        return static_cast<const SoundButton&>(*button).shows(entry);
    };
    if (!std::ranges::equal(sounds->all(), entries, isShown)) {
        Shelf::Buttons buttons;
        for (const auto& entry : entries)
            buttons.push_back(std::make_unique<SoundButton>(*this, entry));
        sounds->fill(std::move(buttons));
    }
    sounds->setWords(headingOf(chosen, entries.size()),
                     chosen.kind == SoundFolder::Kind::song
                         ? "Save as can put a sound in here."
                         : "No sounds in here yet. Save as can put one into this folder.");
    for (const auto& button : sounds->all()) {
        button->setToggleState(static_cast<const SoundButton&>(*button).which == inUse, juce::dontSendNotification);
        button->setEnabled(!isSaving);
    }
    const auto isOtherFolder = chosen != shown;
    shown = chosen;
    if (isOtherFolder)
        sounds->scrollToTop();
    if (std::exchange(lastInUse, inUse) != inUse || isOtherFolder)
        sounds->showChosen();
}

std::optional<ListSide::Owned> SoundList::inHand() const
{
    const auto& presets = instrument.presets();
    if (wasFolderPressed && chosen.kind == SoundFolder::Kind::own)
        return ListSide::Owned{std::nullopt, chosen.name, chosen.shownName(), presets.soundsIn(chosen).size()};
    const auto preset = instrument.preset();
    if (!preset || preset->isBuiltIn())
        return std::nullopt;
    return ListSide::Owned{.sound = preset->id,
                           .shownName = nameWithFolder(toText(preset->sound->name), preset->folder.shownName())};
}

Status SoundList::deleteOwned(const ListSide::Owned& owned)
{
    const auto isGone = owned.isFolder() ? instrument.deleteFolder(owned.folder) : instrument.deletePreset();
    refresh();
    return isGone;
}

} // namespace iconsequence
