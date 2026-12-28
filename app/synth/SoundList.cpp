#include "SoundList.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int sideWidth = 180;
constexpr int ownShelfWidth = 290; // Two in a row. What is left shows all 21 built-in sounds without scrolling.
constexpr int leastSoundWidth = 105;
constexpr int rowsInView = 3;
constexpr int soundGap = 4;
constexpr int shelfHeadingHeight = 15;
constexpr int gapBeforeOwn = 14;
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

class SoundList::SoundButton final : public juce::TextButton {
public:
    SoundButton(SoundList& list, const juce::Viewport& viewport, const PresetList::Entry& entry)
        : TextButton(toText(entry.sound->name)), sound(*entry.sound), folder(entry.folder)
    {
        setTooltip(toText(entry.isOwn ? sound.name : entry.purpose)); // A long name does not fit on the button.
        onClick = [this, &list, &viewport] {
            if (viewport.isCurrentlyScrollingOnDrag())
                return;
            // Copies first, because the button may be gone once the list follows the change.
            const auto chosen = sound;
            const auto chosenFolder = folder;
            auto& player = list.preview;
            const auto isChosenAgain = list.instrument.hasAlready(chosen, chosenFolder);
            list.instrument.load(chosen, chosenFolder);
            player.hearChosenPreset(isChosenAgain);
        };
    }

    bool shows(const PresetList::Entry& entry) const { return sound == *entry.sound && folder == entry.folder; }
    OwnPresetId id() const { return {sound.name, folder}; }

private:
    const Instrument sound;
    const std::string folder;
};

// The built-in sounds, or the person's own, in rows that scroll up and down when there are many.
class SoundList::Shelf final : public juce::Component {
public:
    Shelf(SoundList& listToFill, juce::String headingToShow, bool holdsOwnSounds)
        : list(listToFill), heading(std::move(headingToShow)), holdsOwn(holdsOwnSounds)
    {
        viewport.setViewedComponent(&content, false);
        viewport.setScrollBarsShown(true, false);
        viewport.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::nonHover);
        addAndMakeVisible(viewport);
    }

    void refresh()
    {
        auto entries = list.instrument.presets().all();
        std::erase_if(entries, [this](const auto& entry) { return entry.isOwn != holdsOwn; });
        if (!showsExactly(entries)) {
            buttons.clear();
            for (const auto& entry : entries)
                content.addAndMakeVisible(buttons.add(std::make_unique<SoundButton>(list, viewport, entry)));
            placeButtons();
        }
        const auto current = list.instrument.preset();
        const auto inUse = current ? current->id() : OwnPresetId{};
        for (auto* button : buttons)
            button->setToggleState(isSamePreset(inUse, button->id()), juce::dontSendNotification);
        if (!isSamePreset(std::exchange(lastInUse, inUse), inUse))
            showSoundInUse();
    }

    void resized() override
    {
        viewport.setBounds(getLocalBounds().withTrimmedTop(shelfHeadingHeight));
        placeButtons();
        showSoundInUse();
    }

    void paint(juce::Graphics& g) override
    {
        if (buttons.isEmpty())
            return;
        g.setColour(look::colour::textQuiet);
        g.setFont(look::font::label());
        g.drawText(heading, getLocalBounds().removeFromTop(shelfHeadingHeight), juce::Justification::centredLeft);
    }

private:
    // The room for the scroll bar stays free, so that no button moves when it comes.
    void placeButtons()
    {
        const auto width = viewport.getWidth() - viewport.getScrollBarThickness();
        const auto columns = juce::jmax(1, width / leastSoundWidth);
        const auto columnWidth = width / columns;
        const auto rowHeight = viewport.getHeight() / rowsInView;
        for (int index = 0; index < buttons.size(); ++index)
            buttons[index]->setBounds(index % columns * columnWidth, index / columns * rowHeight,
                                      columnWidth - soundGap, rowHeight - soundGap);
        content.setSize(width, buttons.isEmpty() ? 0 : buttons.getLast()->getBottom());
        repaint();
    }

    void showSoundInUse()
    {
        for (const auto* button : buttons) {
            if (!button->getToggleState())
                continue;
            const auto view = viewport.getViewArea();
            if (button->getY() < view.getY())
                viewport.setViewPosition(0, button->getY());
            else if (button->getBottom() > view.getBottom())
                viewport.setViewPosition(0, button->getBottom() - view.getHeight());
        }
    }

    bool showsExactly(const std::vector<PresetList::Entry>& entries) const
    {
        if (static_cast<int>(entries.size()) != buttons.size())
            return false;
        for (int index = 0; index < buttons.size(); ++index)
            if (!buttons[index]->shows(entries[static_cast<size_t>(index)]))
                return false;
        return true;
    }

    SoundList& list;
    const juce::String heading;
    const bool holdsOwn;
    OwnPresetId lastInUse;
    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<SoundButton> buttons;
};

SoundList::SoundList(OpenInstrument& openInstrument, NotePreview& notePreview)
    : instrument(openInstrument),
      preview(notePreview),
      builtIn(std::make_unique<Shelf>(*this, "BUILT IN", false)),
      own(std::make_unique<Shelf>(*this, "YOUR OWN", true))
{
    setTitle("Sounds");
    heading.setFont(look::font::label());
    look::setColour(heading, juce::Label::textColourId, &look::Skin::textQuiet);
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
    addAndMakeVisible(*builtIn);
    addAndMakeVisible(*own);
    askBeforeDeleting(std::nullopt);
}

void SoundList::refresh()
{
    builtIn->refresh();
    own->refresh();
    const auto ownInUse = ownSoundInUse();
    rename.setVisible(ownInUse.has_value());
    remove.setVisible(ownInUse.has_value());
    if (soundToDelete && !(ownInUse && isSamePreset(*soundToDelete, *ownInUse)))
        askBeforeDeleting(std::nullopt);
    done.setEnabled(!instrument.isEmptySlot());
    heading.setText((instrument.isEmptySlot() ? "Choose a sound for the new instrument " : "Sound for instrument ") +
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

    own->setBounds(area.removeFromRight(ownShelfWidth));
    area.removeFromRight(gapBeforeOwn);
    builtIn->setBounds(area);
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
