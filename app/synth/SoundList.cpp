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
constexpr double deleteWarningMilliseconds = 500.0; // How long Really delete? must show before a press can delete.
constexpr int nameInQuestionWidth = 140;            // One line of the button, beside its warning sign.

juce::String quoted(const juce::String& name)
{
    return juce::String::fromUTF8("“") + name + juce::String::fromUTF8("”");
}

// The spaces in the name never end a line. A long name keeps its end, because that is where a number stands.
juce::String askToDelete(const juce::String& name)
{
    auto line = quoted(name) + "?";
    for (int left = name.length() - 1;
         left > 0 && juce::GlyphArrangement::getStringWidthInt(look::font::body(), line) > nameInQuestionWidth; --left)
        line = quoted(name.substring(0, left - left / 3).trimEnd() + juce::String::fromUTF8("…") +
                      name.getLastCharacters(left / 3).trimStart()) +
               "?";
    constexpr juce::juce_wchar noBreakSpace = 0xa0;
    return "Really delete " + line.replaceCharacter(' ', noBreakSpace);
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
            list.instrument.load(chosen, chosenFolder);
            player.hearChosenSound();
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
    heading.setColour(juce::Label::textColourId, look::colour::textQuiet);
    heading.setMinimumHorizontalScale(1.0f);
    done.onClick = [this] { onDone(); };
    rename.onClick = [this] { onRename(); };
    remove.addMouseListener(this, false);
    remove.onStateChange = [this] { // JUCE puts it down for a key too, and once more when the mouse lets go.
        if (remove.isDown() && !isHeldByMouse)
            beginPress();
    };
    remove.onClick = [this] {
        if (!soundToDelete) {
            askBeforeDeleting(ownSoundInUse());
            return;
        }
        const auto mayDelete = std::exchange(pressMayDelete, std::nullopt);
        if (mayDelete.value_or(questionHasWaitedLongEnough()))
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
    remove.setVisible(ownInUse.has_value());
    if (soundToDelete && !(ownInUse && isSamePreset(*soundToDelete, *ownInUse)))
        askBeforeDeleting(std::nullopt);
    rename.setVisible(ownInUse && !soundToDelete);
    done.setEnabled(!instrument.isEmptySlot());
    heading.setText((instrument.isEmptySlot() ? "Choose a sound for the new instrument " : "Sound for instrument ") +
                        juce::String(instrument.number().value()),
                    juce::dontSendNotification);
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
    if (!soundToDelete) { // Or else the question needs the room.
        rename.setBounds(ownRow.removeFromLeft((ownRow.getWidth() - look::size::gap) / 2));
        ownRow.removeFromLeft(look::size::gap);
    }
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

void SoundList::mouseDown(const juce::MouseEvent& event)
{
    if (event.eventComponent != &remove)
        return;
    isHeldByMouse = true;
    beginPress();
}

void SoundList::mouseUp(const juce::MouseEvent& event)
{
    if (event.eventComponent == &remove)
        isHeldByMouse = false;
}

bool SoundList::questionHasWaitedLongEnough() const
{
    return soundToDelete &&
           juce::Time::getMillisecondCounterHiRes() - questionShownSince >= deleteWarningMilliseconds;
}

void SoundList::beginPress()
{
    pressMayDelete = questionHasWaitedLongEnough();
}

// Deleting a preset is not part of the song, so undo cannot bring it back.
void SoundList::askBeforeDeleting(std::optional<OwnPresetId> id)
{
    const auto isNewQuestion = id.has_value() != soundToDelete.has_value() ||
                               (id && soundToDelete && !isSamePreset(*id, *soundToDelete));
    soundToDelete = std::move(id);
    if (isNewQuestion) {
        questionShownSince = juce::Time::getMillisecondCounterHiRes();
        pressMayDelete.reset();
    }
    const auto isAsking = soundToDelete.has_value();
    const auto name = isAsking ? toText(soundToDelete->name) : juce::String{};
    remove.setButtonText(isAsking ? askToDelete(name) : "Delete");
    remove.setTooltip(isAsking ? "Tap again to delete " + quoted(name) + " for good"
                               : "Deletes your own sound from this list. Songs that use it keep it.");
    rename.setVisible(!isAsking && ownSoundInUse());
    resized();
    look::setWarning(remove, isAsking);
    if (isAsking && remove.hasKeyboardFocus(false))
        done.grabKeyboardFocus(); // So that Return does not answer when it is held or pressed once more.
    if (isAsking)
        startTimer(1000 * secondsToConfirm);
    else
        stopTimer();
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
