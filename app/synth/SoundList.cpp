#include "SoundList.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr auto howToMove = "\nDrag it onto one of your folders to move it there, or onto This song to copy it";
constexpr auto howToCopy = "\nDrag it onto one of your folders to copy it there";

class FavoriteStar final : public juce::Button {
public:
    static constexpr int size = 20;

    explicit FavoriteStar(const juce::Button& soundButton) : Button("Favorite"), sound(soundButton)
    {
        setToggleable(true);
        setWantsKeyboardFocus(false); // Tab still steps through the sounds.
    }

    void paintButton(juce::Graphics& g, bool hovered, bool down) override
    {
        juce::Path star;
        star.addStar(getLocalBounds().toFloat().getCentre(), 5, 3.4f, 7.0f);
        const auto ink = sound.getToggleState()        ? look::colour::textOnActive
                         : getToggleState() || hovered ? look::colour::active
                                                       : look::colour::textQuiet;
        g.setColour(ink.withMultipliedAlpha(isEnabled() ? 1.0f : 0.5f));
        if (getToggleState() != down)
            g.fillPath(star);
        else
            g.strokePath(star, juce::PathStrokeType{hovered ? 1.8f : 1.2f});
    }

private:
    const juce::Button& sound;
};
} // namespace

class SoundList::FolderButton final : public juce::TextButton {
public:
    FolderButton(SoundList& list, SoundFolder folderToOpen)
        : TextButton(folderToOpen.shownName()), folder(std::move(folderToOpen))
    {
        if (folder.kind == SoundFolder::Kind::defaults && !folder.name.empty())
            setTitle("Factory folder " + folder.shownName());
        setTooltip("Shows the sounds in " + folder.shownName());
        onClick = [this, &list] {
            if (!list.folders->isScrolling())
                list.choose(folder);
        };
    }

    void focusGained(FocusChangeType cause) override
    {
        Button::focusGained(cause);
        if (cause != focusChangedByTabKey)
            return;
        auto* viewport = findParentComponentOfClass<juce::Viewport>();
        const auto view = viewport->getViewArea();
        if (getY() < view.getY())
            viewport->setViewPosition(0, getY());
        else if (getBottom() > view.getBottom())
            viewport->setViewPosition(0, getBottom() - view.getHeight());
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

class SoundList::SoundButton final : public PreviewButton<juce::TextButton> {
public:
    SoundButton(SoundList& list, const PresetList::Entry& entry)
        : PreviewButton(list.preview, toText(entry.sound->name)), which(whichIs(entry)), sound(*entry.sound)
    {
        if (entry.isBuiltIn() || entry.isOwn()) {
            look::setFreeAtRight(*this, FavoriteStar::size);
            addAndMakeVisible(star);
            star.setTitle("Favorite " + getButtonText());
            star.onClick = [this, &list] {
                if (list.sounds->isScrolling())
                    return;
                list.order.toggleFavorite(list.chosen, getButtonText());
                list.refresh();
            };
        }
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

    void paintButton(juce::Graphics& g, bool hovered, bool down) override
    {
        TextButton::paintButton(g, hovered, down);
        if (isTarget) {
            g.setColour(look::colour::active);
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1), look::size::corner, 2);
        }
    }

    void resized() override
    {
        star.setBounds(getWidth() - FavoriteStar::size, 0, FavoriteStar::size, FavoriteStar::size);
    }

    void showFavorite(bool favorite)
    {
        star.setToggleState(favorite, juce::dontSendNotification);
        star.setTooltip(favorite ? "Remove from favorites" : "Add to favorites");
    }

    bool isTarget = false;
    bool isBuiltIn() const { return which.first == SoundId{}; }
    bool shows(const PresetList::Entry& entry) const { return sound == *entry.sound && which == whichIs(entry); }

    const WhichSound which;

private:
    FavoriteStar star{*this};
    const Instrument sound;
};

// One line under In use. It keeps no sound itself, because that of its instrument can change at any time.
class SoundList::InstrumentButton final : public PreviewButton<juce::TextButton> {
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

SoundList::SoundList(OpenInstrument& openInstrument, NotePreview& notePreview, juce::PropertySet& settings)
    : instrument(openInstrument),
      preview(notePreview),
      side({.noun = openInstrument.presets().noun(),
            .done = "Edit",
            .whereDoneLeads = "Goes back to the controls of this sound",
            .afterDelete = "Instruments that use it keep it.",
            .afterDeleteFolder = "Instruments that use them keep them."},
           &setInstrument),
      folders(std::make_unique<Shelf>()),
      sounds(std::make_unique<Shelf>()),
      instruments(std::make_unique<Shelf>()),
      order(settings),
      drag(sounds->view(), folders->view(),
           {.entryOn = [this](const juce::MouseEvent& press) -> std::optional<SoundDrag::Entry> {
                const auto* button = dynamic_cast<const SoundButton*>(press.eventComponent);
                if (!button || isSaving || (button->isBuiltIn() && order.mode() != SoundOrder::Mode::custom))
                    return std::nullopt;
                const auto name = button->getButtonText();
                return SoundDrag::Entry{{button->which.first, name.toStdString()}, name};
            },
            .targetAt = [this](juce::Point<int> place) -> std::optional<Drop> {
                if (folders->view().getLocalBounds().contains(place))
                    return chosen.kind == SoundFolder::Kind::defaults ? std::nullopt : targetAt(place);
                if (order.mode() != SoundOrder::Mode::custom || chosen.kind == SoundFolder::Kind::song)
                    return std::nullopt;
                const auto point = sounds->view().getLocalPoint(&folders->view(), place);
                const auto* target = dynamic_cast<const SoundButton*>(sounds->view().getComponentAt(point));
                const auto source = toText(drag.carried()->second);
                if (!target || target->getButtonText() == source ||
                    order.isFavorite(source) != order.isFavorite(target->getButtonText()))
                    return std::nullopt;
                return target->getButtonText();
            },
            .areaAt = [this](juce::Point<int> place) { return folders->areaAt(place); }}),
      dragInUse(instruments->view(), folders->view(),
                {.entryOn = [this](const juce::MouseEvent& press) -> std::optional<InstrumentDrag::Entry> {
                     const auto* button = dynamic_cast<const InstrumentButton*>(press.eventComponent);
                     if (button == nullptr || isSaving)
                         return std::nullopt;
                     return InstrumentDrag::Entry{button->number, button->getButtonText()};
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
    drag.alsoDropOnSource = true;
    drag.changed = dragInUse.changed = [this] { showTarget(); };
    dragInUse.dropped = [this](const auto& what, const SoundFolder& folder) { onDrop(what, folder); };
    drag.dropped = [this](const WhichSound& from, const Drop& to) {
        if (const auto* folder = std::get_if<SoundFolder>(&to))
            return onDrop(from.first, *folder);
        order.swap(chosen, toText(from.second), std::get<juce::String>(to));
        refresh();
    };
    const auto addMode = [this](juce::TextButton& button, SoundOrder::Mode mode, const char* tip) {
        button.setTooltip(tip);
        button.onClick = [this, mode] {
            order.select(mode);
            refresh();
            sounds->scrollToTop();
        };
        addAndMakeVisible(button);
    };
    addMode(custom, SoundOrder::Mode::custom, "Drag a sound onto another to swap their places");
    addMode(soundOrder, SoundOrder::Mode::sound, "Order sounds from clean to rough");
    addMode(alphabetic, SoundOrder::Mode::alphabetic, "Order sounds by name");
    order.scoresReady = [list = SafePointer<SoundList>{this}] {
        if (!list || list->isSaving || list->order.mode() == SoundOrder::Mode::alphabetic)
            return;
        if (list->sounds->isMouseButtonDown(true))
            juce::Timer::callAfterDelay(50, list->order.scoresReady);
        else
            list->refresh();
    };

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
    area.removeFromRight(look::size::gap);
    if (!instruments->isVisible()) {
        auto modes = area.removeFromRight(74).withTrimmedTop(Shelf::headingHeight);
        const int row = modes.getHeight() / Shelf::rowsInView;
        for (auto* button : {&custom, &soundOrder, &alphabetic})
            button->setBounds(modes.removeFromTop(row).withTrimmedBottom(Shelf::gapBetweenButtons));
        area.removeFromRight(Shelf::gapBetweenButtons);
    }
    folders->setBounds(area.removeFromLeft(instrument.presets().hasFactoryFolders() ? 432 : 222));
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
        chosen = *std::ranges::find(all, SoundFolder::Kind::defaults, &SoundFolder::kind);
    const auto folderOn = [](const auto& button) { return static_cast<const FolderButton&>(*button).folder; };
    if (!std::ranges::equal(folders->all(), all, {}, folderOn)) {
        Shelf::Buttons buttons;
        for (const auto& folder : all) {
            auto button = std::make_unique<FolderButton>(*this, folder);
            const auto sameFamily = [&](const SoundFolder& other) {
                return other.kind == SoundFolder::Kind::defaults && !other.name.empty() &&
                       isSameName(other.name, folder.name);
            };
            if (folder.kind == SoundFolder::Kind::own && std::ranges::any_of(all, sameFamily)) {
                auto label = folder.shownName() + " (yours)";
                const auto taken = [&](const SoundFolder& other) {
                    return isSameName(other.name, label.toStdString());
                };
                for (int number = 2; std::ranges::any_of(all, taken); ++number)
                    label = folder.shownName() + " (yours " + juce::String(number) + ")";
                button->setButtonText(label);
            }
            buttons.push_back(std::move(button));
        }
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
    for (const auto& button : sounds->all()) {
        auto& target = static_cast<SoundButton&>(*button);
        const bool under = drag.target() == Drop{button->getButtonText()};
        if (std::exchange(target.isTarget, under) != under)
            target.repaint();
    }
    for (const auto& button : folders->all()) {
        auto& target = static_cast<FolderButton&>(*button);
        target.setTarget(drag.target() == Drop{target.folder} || dragInUse.target() == target.folder);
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
    auto entries = instrument.presets().soundsIn(chosen);
    for (auto* button : {&custom, &soundOrder, &alphabetic}) {
        button->setVisible(chosen.kind != SoundFolder::Kind::song);
        button->setEnabled(!isSaving);
    }
    custom.setToggleState(order.mode() == SoundOrder::Mode::custom, juce::dontSendNotification);
    soundOrder.setToggleState(order.mode() == SoundOrder::Mode::sound, juce::dontSendNotification);
    alphabetic.setToggleState(order.mode() == SoundOrder::Mode::alphabetic, juce::dontSendNotification);
    order.arrange(chosen, entries);
    const auto isShown = [](const auto& button, const PresetList::Entry& entry) {
        return static_cast<const SoundButton&>(*button).shows(entry);
    };
    if (!std::ranges::equal(sounds->all(), entries, isShown)) {
        Shelf::Buttons buttons;
        for (const auto& entry : entries)
            buttons.push_back(std::make_unique<SoundButton>(*this, entry));
        drag.stop();
        sounds->fill(std::move(buttons));
    }
    sounds->setWords(headingOf(chosen, entries.size()),
                     chosen.kind == SoundFolder::Kind::song
                         ? "Save as can put a sound in here."
                         : "No sounds in here yet. Save as can put one into this folder.");
    for (const auto& button : sounds->all()) {
        auto& sound = static_cast<SoundButton&>(*button);
        sound.showFavorite(order.isFavorite(sound.getButtonText()));
        sound.setToggleState(sound.which == inUse, juce::dontSendNotification);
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
