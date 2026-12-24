#include "SoundList.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int sideWidth = 180;
constexpr int soundsOnTopOfEachOther = 3;
constexpr int soundWidth = 130;
constexpr int soundGap = 4;
constexpr int shelfHeadingHeight = 15;
constexpr int gapBeforeOwn = 14;
constexpr int secondsToConfirm = 4;
} // namespace

class SoundList::SoundButton final : public juce::TextButton {
public:
    SoundButton(SoundList& list, const PresetList::Entry& entry)
        : TextButton(toText(entry.sound->name)), sound(*entry.sound)
    {
        setTooltip(toText(entry.purpose));
        onClick = [this, &list] {
            if (list.viewport.isCurrentlyScrollingOnDrag())
                return;
            // Copies first, because the button may be gone once the list follows the change.
            const auto chosen = sound;
            auto& player = list.preview;
            list.instrument.load(chosen);
            player.playShortNote();
        };
    }

    const Instrument& loads() const { return sound; }

private:
    Instrument sound;
};

// The buttons themselves, in columns that go off to the right when there are many.
class SoundList::Shelf final : public juce::Component {
public:
    explicit Shelf(SoundList& listToFill) : list(listToFill) {}

    void refresh()
    {
        const auto entries = list.instrument.presets().all();
        if (!showsExactly(entries)) {
            buttons.clear();
            builtInCount = 0;
            for (const auto& entry : entries) {
                addAndMakeVisible(buttons.add(std::make_unique<SoundButton>(list, entry)));
                builtInCount += entry.isOwn ? 0 : 1;
            }
            placeButtons();
        }
        const auto current = list.instrument.preset();
        for (auto* button : buttons)
            button->setToggleState(current && isSameName(current->sound->name, button->loads().name),
                                   juce::dontSendNotification);
    }

    void placeButtons()
    {
        const auto height = (list.viewport.getMaximumVisibleHeight() - shelfHeadingHeight) / soundsOnTopOfEachOther;
        for (int index = 0; index < buttons.size(); ++index) {
            const auto isOwn = index >= builtInCount;
            const auto place = isOwn ? index - builtInCount : index;
            const auto left = (isOwn ? leftOfOwn() : 0) + place / soundsOnTopOfEachOther * soundWidth;
            buttons[index]->setBounds(left, shelfHeadingHeight + place % soundsOnTopOfEachOther * height,
                                      soundWidth - soundGap, height - soundGap);
        }
        const auto right = buttons.isEmpty() ? 0 : buttons.getLast()->getRight();
        setSize(juce::jmax(right, list.viewport.getMaximumVisibleWidth()), list.viewport.getMaximumVisibleHeight());
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(look::colour::textQuiet);
        g.setFont(look::font::label());
        g.drawText("BUILT IN", 0, 0, soundWidth, shelfHeadingHeight, juce::Justification::centredLeft);
        if (buttons.size() > builtInCount)
            g.drawText("YOUR OWN", leftOfOwn(), 0, soundWidth, shelfHeadingHeight, juce::Justification::centredLeft);
    }

    void showCurrent()
    {
        for (auto* button : buttons)
            if (button->getToggleState() && !list.viewport.getViewArea().contains(button->getBounds()))
                list.viewport.setViewPosition(button->getX(), 0);
    }

private:
    bool showsExactly(const std::vector<PresetList::Entry>& entries) const
    {
        if (static_cast<int>(entries.size()) != buttons.size())
            return false;
        for (int index = 0; index < buttons.size(); ++index)
            if (*entries[static_cast<size_t>(index)].sound != buttons[index]->loads())
                return false;
        return true;
    }

    int leftOfOwn() const
    {
        const auto columns = (builtInCount + soundsOnTopOfEachOther - 1) / soundsOnTopOfEachOther;
        return columns * soundWidth + gapBeforeOwn;
    }

    SoundList& list;
    juce::OwnedArray<SoundButton> buttons;
    int builtInCount = 0;
};

SoundList::SoundList(OpenInstrument& openInstrument, NotePreview& notePreview)
    : instrument(openInstrument), preview(notePreview), shelf(std::make_unique<Shelf>(*this))
{
    setTitle("Sounds");
    heading.setFont(look::font::label());
    heading.setColour(juce::Label::textColourId, look::colour::textQuiet);
    heading.setMinimumHorizontalScale(1.0f);
    done.onClick = [this] { onDone(); };
    rename.onClick = [this] { onRename(); };
    remove.onClick = [this] { soundToDelete ? deleteOwn() : askBeforeDeleting(ownSoundInUse()); };
    done.setTooltip("Goes back to the controls of this sound");
    rename.setTooltip("Gives your own sound another name");
    viewport.setViewedComponent(shelf.get(), false);
    viewport.setScrollBarsShown(false, true);
    viewport.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::nonHover);

    addAndMakeVisible(heading);
    addAndMakeVisible(done);
    addChildComponent(rename);
    addChildComponent(remove);
    addAndMakeVisible(viewport);
    askBeforeDeleting(std::nullopt);
}

void SoundList::refresh()
{
    shelf->refresh();
    const auto own = ownSoundInUse();
    rename.setVisible(own.has_value());
    remove.setVisible(own.has_value());
    if (soundToDelete != own)
        askBeforeDeleting(std::nullopt);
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
    rename.setBounds(ownRow.removeFromLeft((ownRow.getWidth() - look::size::gap) / 2));
    ownRow.removeFromLeft(look::size::gap);
    remove.setBounds(ownRow);

    viewport.setBounds(area);
    shelf->placeButtons();
    shelf->showCurrent();
}

std::optional<std::string> SoundList::ownSoundInUse() const
{
    const auto preset = instrument.preset();
    return preset && preset->isOwn ? std::optional{preset->sound->name} : std::nullopt;
}

// Deleting a preset is not part of the song, so undo cannot bring it back.
void SoundList::askBeforeDeleting(std::optional<std::string> name)
{
    soundToDelete = std::move(name);
    const auto isAsking = soundToDelete.has_value();
    remove.setButtonText(isAsking ? "Really delete?" : "Delete");
    remove.setTooltip(isAsking ? "Tap again to delete your sound for good"
                               : "Deletes your own sound from this list. Songs that use it keep it.");
    if (isAsking)
        startTimer(1000 * secondsToConfirm);
    else
        stopTimer();
}

void SoundList::deleteOwn()
{
    const auto agreedTo = std::exchange(soundToDelete, std::nullopt);
    askBeforeDeleting(std::nullopt);
    if (agreedTo && agreedTo == ownSoundInUse())
        juce::ignoreUnused(instrument.presets().own().remove(*agreedTo));
    refresh();
}

} // namespace iconsequence
