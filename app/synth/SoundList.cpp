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

juce::String quoted(const juce::String& name)
{
    return juce::String::fromUTF8("“") + name + juce::String::fromUTF8("”");
}

juce::String askToDelete(const OwnPresetId& id)
{
    return "Really delete " + quoted(toText(id.name)) + "?";
}
} // namespace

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
    // Without a folder, it makes a new one.
    FolderButton(SoundList& list, std::optional<SoundFolder> folderToOpen)
        : TextButton(folderToOpen ? folderToOpen->shownName() : "+ New folder"), folder(std::move(folderToOpen))
    {
        // A long name does not fit on the button.
        setTooltip(folder ? "Shows the sounds in " + folder->shownName() : "Makes a folder for your own sounds");
        if (!folder)
            setTitle("New folder"); // For a screen reader.
        onClick = [this, &list] {
            if (list.folders->isScrolling())
                return;
            if (folder)
                list.choose(*folder);
            else
                list.onNewFolder();
        };
    }

    const std::optional<SoundFolder> folder;
};

class SoundList::SoundButton final : public juce::TextButton {
public:
    SoundButton(SoundList& list, const PresetList::Entry& entry)
        : TextButton(toText(entry.sound->name)), sound(*entry.sound), number(entry.number)
    {
        setTooltip(toText(entry.isOwn ? sound.name : entry.purpose)); // A long name does not fit on the button.
        onClick = [this, &list] {
            if (list.sounds->isScrolling())
                return;
            // Copies first, because the button may be gone once the list follows the change.
            const auto wanted = sound;
            const auto from = number;
            auto& player = list.preview;
            const auto isChosenAgain = list.instrument.hasAlready(wanted, from);
            list.instrument.load(wanted, from);
            player.hearChosenPreset(isChosenAgain);
        };
    }

    bool shows(const PresetList::Entry& entry) const { return sound == *entry.sound && number == entry.number; }
    WhichSound which() const { return {number, number > 0 ? std::string{} : sound.name}; }

private:
    const Instrument sound;
    const OwnPresetNumber number;
};

SoundList::SoundList(OpenInstrument& openInstrument, NotePreview& notePreview)
    : instrument(openInstrument),
      preview(notePreview),
      folders(std::make_unique<Shelf>()),
      sounds(std::make_unique<Shelf>())
{
    setTitle("Sounds");
    heading.setFont(look::font::label());
    heading.setColour(juce::Label::textColourId, look::colour::textQuiet);
    heading.setMinimumHorizontalScale(1.0f);
    done.onClick = [this] { onDone(); };
    rename.onClick = [this] { onRename(); };
    remove.onClick = [this] {
        const auto wasMeant = deleting.wasMeant();
        if (!soundToDelete)
            askBeforeDeleting(ownSoundInUse());
        else if (wasMeant)
            deleteOwn();
    };
    done.setTooltip("Goes back to the controls of this sound");
    rename.setTooltip("Gives your own sound another name");

    addAndMakeVisible(heading);
    addAndMakeVisible(done);
    addChildComponent(rename);
    addChildComponent(remove);
    addAndMakeVisible(*folders);
    addAndMakeVisible(*sounds);
    folders->setWords("FOLDERS", {});
    askBeforeDeleting(std::nullopt);
}

void SoundList::refresh(const std::optional<std::string>& folderToSaveIn)
{
    const auto wasSaving = std::exchange(isSaving, folderToSaveIn.has_value());
    const auto preset = instrument.preset();
    const auto inUse = preset ? std::optional{WhichSound{preset->number, preset->isOwn ? "" : preset->sound->name}}
                              : std::nullopt;
    if (isSaving)
        chosen = {SoundFolder::Kind::own, *folderToSaveIn};
    else if (preset && (wasSaving || inUse != lastInUse))
        chosen = preset->place();
    showFolders();
    showSounds(inUse);
    const auto ownInUse = ownSoundInUse();
    rename.setVisible(ownInUse && !isSaving);
    remove.setVisible(ownInUse && !isSaving);
    if (soundToDelete && (isSaving || !ownInUse || !isSamePreset(*soundToDelete, *ownInUse)))
        askBeforeDeleting(std::nullopt);
    done.setVisible(!isSaving);
    done.setEnabled(!instrument.isEmptySlot());
    heading.setText(isSaving ? juce::String{"Choose the folder for your sound"}
                             : (instrument.isEmptySlot() ? "Choose a sound for the new instrument "
                                                         : "Sound for instrument ") +
                                   juce::String(instrument.number().value()),
                    juce::dontSendNotification);
}

// The question stands in the place of the heading. A label would cut off the end of a name in one long word.
void SoundList::paint(juce::Graphics& g)
{
    if (!soundToDelete)
        return;
    juce::AttributedString question{askToDelete(*soundToDelete)};
    question.setFont(look::font::body());
    question.setColour(look::colour::text);
    question.setJustification(juce::Justification::centredLeft);
    question.setWordWrap(juce::AttributedString::byChar); // Between words, and inside those longer than a line.
    question.draw(g, heading.getBorderSize().subtractedFrom(heading.getBounds()).toFloat());
}

void SoundList::resized()
{
    auto area = getLocalBounds();
    auto side = area.removeFromLeft(sideWidth);
    area.removeFromLeft(2 * look::size::gap);
    heading.setBounds(side.removeFromTop(side.getHeight() - 2 * look::size::touchTarget - look::size::gap));
    done.setBounds(side.removeFromBottom(look::size::touchTarget));
    side.removeFromBottom(look::size::gap);
    auto ownRow = side.removeFromBottom(look::size::touchTarget);
    rename.setBounds(ownRow.removeFromLeft((ownRow.getWidth() - look::size::gap) / 2));
    ownRow.removeFromLeft(look::size::gap);
    remove.setBounds(ownRow);

    folders->setBounds(area.removeFromLeft(foldersWidth));
    area.removeFromLeft(gapBetweenLists);
    sounds->setBounds(area);
}

void SoundList::choose(SoundFolder folder)
{
    if (isSaving)
        return onSaveInto(folder.name);
    chosen = std::move(folder);
    if (chosen.kind == SoundFolder::Kind::own)
        instrument.useFolder(chosen.name);
    refresh();
}

void SoundList::showFolders()
{
    const auto inList = instrument.presets().folders();
    if (std::ranges::find(inList, chosen) == inList.end())
        chosen = SoundFolder{};
    std::vector<std::optional<SoundFolder>> all{inList.begin(), inList.end()};
    all.push_back(std::nullopt);
    const auto folderOn = [](const auto& button) { return static_cast<const FolderButton&>(*button).folder; };
    if (!std::ranges::equal(folders->all(), all, {}, folderOn)) {
        Shelf::Buttons buttons;
        for (const auto& folder : all)
            buttons.push_back(std::make_unique<FolderButton>(*this, folder));
        folders->fill(std::move(buttons));
    }
    for (const auto& button : folders->all()) {
        button->setToggleState(folderOn(button) == chosen, juce::dontSendNotification);
        button->setEnabled(!isSaving || folderOn(button) != SoundFolder{}); // Nobody can save into Defaults.
    }
    if (chosen != shown)
        folders->showChosen();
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
    const auto count = juce::String(entries.size()) + (entries.size() == 1 ? " SOUND" : " SOUNDS");
    sounds->setWords(chosen.shownName().toUpperCase() + ", " + count,
                     "No sounds in here yet. Save as can put one into this folder.");
    for (const auto& button : sounds->all()) {
        button->setToggleState(static_cast<const SoundButton&>(*button).which() == inUse, juce::dontSendNotification);
        button->setEnabled(!isSaving);
    }
    const auto isOtherFolder = chosen != shown;
    shown = chosen;
    if (isOtherFolder)
        sounds->scrollToTop();
    if (std::exchange(lastInUse, inUse) != inUse || isOtherFolder)
        sounds->showChosen();
}

std::optional<OwnPresetId> SoundList::ownSoundInUse() const
{
    const auto preset = instrument.preset();
    return preset && preset->isOwn ? std::optional{preset->id()} : std::nullopt;
}

// Deleting a preset is not part of the song, so undo cannot bring it back.
void SoundList::askBeforeDeleting(std::optional<OwnPresetId> id)
{
    const auto isNewQuestion = id.has_value() != soundToDelete.has_value() ||
                               (id && soundToDelete && !isSamePreset(*id, *soundToDelete));
    soundToDelete = std::move(id);
    if (isNewQuestion)
        deleting.warningAppears();
    const auto isAsking = soundToDelete.has_value();
    heading.setVisible(!isAsking);
    repaint();
    remove.setButtonText(isAsking ? "Really delete?" : "Delete");
    remove.setTitle(isAsking ? askToDelete(*soundToDelete) : juce::String{}); // For a screen reader.
    remove.setTooltip(isAsking ? "Tap again to delete " + quoted(toText(soundToDelete->name))
                               : "Deletes your own sound from this list. Songs that use it keep it.");
    rename.setEnabled(!isAsking); // It stays where it is, so that a click there by mistake does not delete.
    look::setWarning(remove, isAsking);
    remove.setMouseClickGrabsKeyboardFocus(!isAsking); // A click that asks leads the focus to Show controls, see below.
    if (isAsking) {
        deleting.moveOldFocusTo(done); // So that Return does not answer when it is held or pressed once more.
        startTimer(1000 * secondsToConfirm);
    } else {
        stopTimer();
    }
}

void SoundList::deleteOwn()
{
    const auto agreedTo = std::exchange(soundToDelete, std::nullopt);
    askBeforeDeleting(std::nullopt);
    const auto inUse = ownSoundInUse();
    if (agreedTo && inUse && isSamePreset(*agreedTo, *inUse))
        juce::ignoreUnused(instrument.deletePreset());
    refresh();
}

} // namespace iconsequence
