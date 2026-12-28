#include "SoundList.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int sideWidth = 180;
constexpr int foldersWidth = 290; // Two in a row. What is left shows all 21 built-in sounds without scrolling.
constexpr int leastButtonWidth = 105;
constexpr int rowsInView = 3;
constexpr int gapBetweenButtons = 4;
constexpr int shelfHeadingHeight = 15;
constexpr int gapBetweenLists = 14;
constexpr int secondsToConfirm = 4;
constexpr int secondsToRead = 6;
constexpr auto howToMove = "\nDrag it onto one of your folders to move it there, or onto This song to copy it";
constexpr auto howToCopy = "\nDrag it onto one of your folders to copy it there";

// The name of the sound is there in full, so that nobody takes "Bass 12" for "Bass 13". When the room is too small, the
// letters get smaller, and then the name of the folder shorter.
juce::TextLayout questionIn(juce::Rectangle<float> room, const juce::String& question)
{
    const auto dots = juce::String::fromUTF8("…");
    const auto layoutOf = [&](const juce::String& words, const juce::Font& font) {
        juce::AttributedString text{words};
        text.setFont(font);
        text.setColour(look::colour::text);
        text.setJustification(juce::Justification::centredLeft);
        text.setWordWrap(juce::AttributedString::byChar); // Between words, and inside those longer than a line.
        juce::TextLayout layout;
        layout.createLayout(text, room.getWidth());
        return layout;
    };
    auto layout = layoutOf(question, look::font::body());
    if (layout.getHeight() > room.getHeight())
        layout = layoutOf(question, look::font::label());
    for (auto letters = question.length() - 2; layout.getHeight() > room.getHeight() && letters > 0; --letters)
        layout = layoutOf(question.substring(0, letters) + dots + "?", look::font::label());
    return layout;
}
} // namespace

juce::String SoundList::Owned::words() const
{
    if (!isFolder())
        return shownName;
    // The name comes last, because questionIn() cuts the end.
    const auto start = soundsInside == 1 ? juce::String{"1 sound and its"}
                                         : juce::String(soundsInside) + " sounds and their";
    return start + " folder " + shownName;
}

// A heading, and buttons below it in rows that scroll up and down when there are many.
class SoundList::Shelf final : public juce::Component {
public:
    using Buttons = std::vector<std::unique_ptr<juce::TextButton>>;

    Shelf()
    {
        viewport.setViewedComponent(&content, false);
        viewport.setScrollBarsShown(true, false);
        viewport.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::nonHover);
        addAndMakeVisible(viewport);
    }

    void setWords(const juce::String& newHeading, const juce::String& newWordsWhenEmpty)
    {
        heading = newHeading;
        wordsWhenEmpty = newWordsWhenEmpty;
        repaint();
    }

    void fill(Buttons newButtons)
    {
        buttons = std::move(newButtons);
        for (const auto& button : buttons)
            content.addAndMakeVisible(*button);
        placeButtons();
    }

    void scrollToTop() { viewport.setViewPosition(0, 0); }

    const Buttons& all() const { return buttons; }
    bool isScrolling() const { return viewport.isCurrentlyScrollingOnDrag(); }

    juce::Viewport& view() { return viewport; }
    const juce::TextButton* buttonAt(juce::Point<int> placeInView) const
    {
        const auto place = content.getLocalPoint(&viewport, placeInView);
        const auto found =
            std::ranges::find_if(buttons, [&](const auto& button) { return button->getBounds().contains(place); });
        return found == buttons.end() ? nullptr : found->get();
    }
    // Of this button, in the view.
    std::optional<juce::Rectangle<int>> areaAt(juce::Point<int> placeInView) const
    {
        const auto* button = buttonAt(placeInView);
        if (button == nullptr)
            return std::nullopt;
        return viewport.getLocalArea(&content, button->getBounds());
    }

    void showChosen()
    {
        for (const auto& button : buttons) {
            if (!button->getToggleState())
                continue;
            const auto view = viewport.getViewArea();
            if (button->getY() < view.getY())
                viewport.setViewPosition(0, button->getY());
            else if (button->getBottom() > view.getBottom())
                viewport.setViewPosition(0, button->getBottom() - view.getHeight());
        }
    }

    void resized() override
    {
        viewport.setBounds(getLocalBounds().withTrimmedTop(shelfHeadingHeight));
        placeButtons();
        showChosen();
    }

    void paint(juce::Graphics& g) override
    {
        auto area = getLocalBounds();
        g.setColour(look::colour::textQuiet);
        g.setFont(look::font::label());
        g.drawText(heading, area.removeFromTop(shelfHeadingHeight), juce::Justification::centredLeft);
        if (buttons.empty())
            g.drawText(wordsWhenEmpty, area, juce::Justification::centred);
    }

private:
    // The room for the scroll bar stays free, so that no button moves when it comes.
    void placeButtons()
    {
        const auto width = viewport.getWidth() - viewport.getScrollBarThickness();
        const auto columns = juce::jmax(1, width / leastButtonWidth);
        const auto columnWidth = width / columns;
        const auto rowHeight = viewport.getHeight() / rowsInView;
        for (int index = 0; index < static_cast<int>(buttons.size()); ++index)
            buttons[static_cast<size_t>(index)]->setBounds(index % columns * columnWidth, index / columns * rowHeight,
                                                           columnWidth - gapBetweenButtons,
                                                           rowHeight - gapBetweenButtons);
        content.setSize(width, buttons.empty() ? 0 : buttons.back()->getBottom());
    }

    juce::String heading, wordsWhenEmpty;
    juce::Viewport viewport;
    juce::Component content;
    Buttons buttons;
};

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

class SoundList::SoundButton final : public juce::TextButton {
public:
    SoundButton(SoundList& list, const PresetList::Entry& entry)
        : TextButton(toText(entry.sound->name)), which(whichIs(entry)), sound(*entry.sound)
    {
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
            owner.instrument.load(wanted, from);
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
class SoundList::InstrumentButton final : public juce::TextButton {
public:
    InstrumentButton(SoundList& list, InstrumentNumber itsNumber) : number(itsNumber)
    {
        onClick = [this, &list] {
            if (list.instruments->isScrolling() || list.dragInUse.takesRelease())
                return;
            const auto isChosenAgain = list.instrument.hasSoundOf(number);
            auto& player = list.preview;
            list.instrument.loadFrom(number);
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
    heading.setFont(look::font::label());
    look::setColour(heading, juce::Label::textColourId, &look::Skin::textQuiet);
    heading.setMinimumHorizontalScale(1.0f);
    heading.setBorderSize({});
    heading.setInterceptsMouseClicks(false, false); // See mouseUp().
    newFolder.onClick = [this] { onNewFolder(); };
    done.onClick = [this] { onDone(); };
    rename.onClick = [this] {
        if (const auto owned = inHand(); owned && owned->isFolder())
            onRenameFolder(owned->folder);
        else
            onRename();
    };
    remove.onClick = [this] {
        const auto wasMeant = deleting.wasMeant();
        const auto owned = inHand();
        const auto losesNothing = owned && owned->isFolder() && owned->soundsInside == 0;
        if (owned && (losesNothing || (wasMeant && toDelete == owned)))
            deleteOwned(*owned);
        else if (!toDelete)
            askBeforeDeleting(owned);
    };
    for (auto* sound : {&drag, &dragInUse}) {
        sound->changed = [this] { showTarget(); };
        sound->dropped = [this](const auto& what, const SoundFolder& folder) { onDrop(what, folder); };
    }
    newFolder.setTooltip("Makes a folder for your own sounds");
    done.setTooltip("Goes back to the controls of this sound");

    addAndMakeVisible(heading);
    addAndMakeVisible(newFolder);
    addAndMakeVisible(done);
    addChildComponent(rename);
    addChildComponent(remove);
    addAndMakeVisible(*folders);
    addAndMakeVisible(*sounds);
    addChildComponent(*instruments);
    folders->setWords("FOLDERS", {});
    askBeforeDeleting(std::nullopt);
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
    const auto owned = isSaving ? std::nullopt : inHand();
    rename.setVisible(owned.has_value());
    remove.setVisible(owned.has_value());
    if (toDelete && toDelete != owned)
        askBeforeDeleting(std::nullopt);
    else
        showWhatIsInHand(owned);
    done.setVisible(!isSaving);
    done.setEnabled(!instrument.isEmptySlot());
    showHeading();
}

// What needs more room than the heading has. It stands in the place of New folder.
juce::String SoundList::longWords() const
{
    if (toDelete)
        return toDelete->question();
    const auto room = heading.getBorderSize().subtractedFrom(heading.getLocalBounds()).getWidth();
    return juce::GlyphArrangement::getStringWidthInt(heading.getFont(), said) > room ? said : juce::String{};
}

void SoundList::showHeading()
{
    const auto hasRoom = longWords().isEmpty();
    newFolder.setVisible(hasRoom);
    repaint();
    const auto usual = isSaving ? juce::String{"Choose a folder for the sound"}
                                : (instrument.isEmptySlot() ? "Sound for new instrument " : "Sound for instrument ") +
                                      juce::String(instrument.number().value());
    heading.setText(hasRoom && said.isNotEmpty() ? said : usual, juce::dontSendNotification);
}

void SoundList::say(const juce::String& text)
{
    askBeforeDeleting(std::nullopt);
    said = text;
    showHeading();
    if (isShowing())
        juce::AccessibilityHandler::postAnnouncement(text, juce::AccessibilityHandler::AnnouncementPriority::medium);
    startTimer(1000 * secondsToRead);
}

void SoundList::timerCallback()
{
    askBeforeDeleting(std::nullopt);
    said.clear();
    showHeading();
}

// A question with a long name needs four lines. A label would cut off the end of a name in one long word.
void SoundList::paint(juce::Graphics& g)
{
    const auto words = longWords();
    if (words.isEmpty())
        return;
    questionIn(questionArea.toFloat(), words).draw(g, questionArea.toFloat());
}

// While no panel is open, the button Edit in the row of the instrument reaches up to where the line above Edit is here.
// So a click on that line is one on Edit.
void SoundList::mouseUp(const juce::MouseEvent& event)
{
    const auto line = heading.getBounds();
    if (done.isVisible() && done.isEnabled() && line.contains(event.getMouseDownPosition()) &&
        line.getUnion(done.getBounds()).contains(event.getPosition()))
        onDone();
}

// The buttons beside the lists are in line with the rows in them. Edit is where the button of that name is while no
// panel is open.
void SoundList::resized()
{
    auto area = getLocalBounds();
    auto side = area.removeFromRight(sideWidth);
    area.removeFromRight(2 * look::size::gap);
    folders->setBounds(area.removeFromLeft(foldersWidth));
    area.removeFromLeft(gapBetweenLists);
    if (instruments->isVisible()) {
        instruments->setBounds(area.removeFromLeft((area.getWidth() - gapBetweenLists) / 2));
        area.removeFromLeft(gapBetweenLists);
    }
    sounds->setBounds(area);

    heading.setBounds(side.removeFromTop(shelfHeadingHeight));
    const auto rowHeight = side.getHeight() / rowsInView;
    const auto takeRow = [&] { return side.removeFromTop(rowHeight).withTrimmedBottom(gapBetweenButtons); };
    done.setBounds(takeRow());
    newFolder.setBounds(takeRow());
    auto ownRow = takeRow();
    questionArea = newFolder.getBounds().withTop(done.getBottom() + 1).withBottom(ownRow.getY() - 1);
    rename.setBounds(ownRow.removeFromLeft((ownRow.getWidth() - gapBetweenButtons) / 2));
    ownRow.removeFromLeft(gapBetweenButtons);
    remove.setBounds(ownRow);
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

std::optional<SoundList::Owned> SoundList::inHand() const
{
    const auto& presets = instrument.presets();
    if (wasFolderPressed && chosen.kind == SoundFolder::Kind::own)
        return Owned{std::nullopt, chosen.name, chosen.shownName(), presets.soundsIn(chosen).size()};
    const auto preset = instrument.preset();
    if (!preset || preset->isBuiltIn())
        return std::nullopt;
    return Owned{.sound = preset->id,
                 .shownName = nameWithFolder(toText(preset->sound->name), preset->folder.shownName())};
}

void SoundList::showWhatIsInHand(const std::optional<Owned>& owned)
{
    const auto isFolder = owned && owned->isFolder();
    rename.setButtonText(isFolder ? "Rename folder" : "Rename");
    rename.setTooltip(isFolder ? "Gives your folder another name" : "Gives this sound another name");
    if (toDelete) {
        remove.setButtonText("Really delete?");
        remove.setTitle(toDelete->question()); // For a screen reader.
        remove.setTooltip("Tap again to delete " + toDelete->words());
        return;
    }
    remove.setButtonText(isFolder ? "Delete folder" : "Delete");
    remove.setTitle({});
    remove.setTooltip(isFolder ? "Deletes your folder and the sounds in it. Instruments that use them keep them."
                               : "Deletes this sound from the list. Instruments that use it keep it.");
}

// Undo brings back only a sound that was saved in the song. The files of the others are not part of it.
void SoundList::askBeforeDeleting(std::optional<Owned> owned)
{
    const auto isNewQuestion = owned != toDelete;
    toDelete = std::move(owned);
    if (isNewQuestion)
        deleting.warningAppears();
    const auto isAsking = toDelete.has_value();
    showHeading();
    showWhatIsInHand(isAsking ? toDelete : inHand());
    rename.setEnabled(!isAsking); // It stays where it is, so that a click there by mistake does not delete.
    look::setWarning(remove, isAsking);
    remove.setMouseClickGrabsKeyboardFocus(!isAsking); // A click that asks leads the focus to Edit, see below.
    if (isAsking) {
        deleting.moveOldFocusTo(done); // So that Return does not answer when it is held or pressed once more.
        startTimer(1000 * secondsToConfirm);
    } else {
        stopTimer();
    }
}

void SoundList::deleteOwned(const Owned& owned)
{
    askBeforeDeleting(std::nullopt);
    const auto isGone = owned.isFolder() ? instrument.deleteFolder(owned.folder) : instrument.deletePreset();
    refresh();
    if (!isGone)
        say(toText(isGone.error().message));
}

} // namespace iconsequence
