#include "SkinSettings.h"
#include "../files/OwnSkins.h"
#include "../look/Skins.h"

namespace iconsequence {

namespace {
constexpr int cardWidth = 144, cardHeight = 108, gapBetweenCards = 12;
constexpr int spaceAround = 10, spaceAboveCards = 8;
constexpr int scrollBarHeight = 8, spaceAboveScrollBar = 3, spaceAboveNote = 4, noteHeight = 19;
constexpr int groupOfCards = 1;
} // namespace

// Its name, too, has the colours of the skin. So the way back can always be read, whatever skin the app has.
class SkinSettings::Card final : public juce::Button {
public:
    Card(const look::NamedSkin& skin, const juce::String& remark, std::function<void()> choose)
        : Button(skin.name), palette(skin.skin)
    {
        setTitle(skin.name);
        setTooltip("Gives the whole app these colours" + remark);
        setClickingTogglesState(true);
        setRadioGroupId(groupOfCards, juce::dontSendNotification);
        setMouseClickGrabsKeyboardFocus(false); // The ring of the focus would hide the edge of the chosen one.
        onClick = [this, choose = std::move(choose)] {
            const auto* cardsInView = findParentComponentOfClass<juce::Viewport>();
            if (getToggleState() &&
                !cardsInView->isCurrentlyScrollingOnDrag()) // Another one loses its light as a click.
                choose();
            onEveryClick();
        };
    }

    std::function<void()> onKeyboardFocus, onEveryClick;

private:
    void focusGained(FocusChangeType cause) override
    {
        Button::focusGained(cause);
        onKeyboardFocus();
    }

    const look::Skin& skin() const { return palette.skin; }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        const auto isChosen = getToggleState();
        constexpr float edgeOfChosen = 3.0f, inside = 9.0f, nameHeight = 24.0f;
        look::drawButtonBody(g, *this, getLocalBounds(), skin().panel, look::colour::outline, isHovered, isPressed);
        if (isChosen && !hasKeyboardFocus(false)) {
            g.setColour(look::colour::active);
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(edgeOfChosen / 2), look::size::corner,
                                   edgeOfChosen);
        }
        auto area = getLocalBounds().toFloat().reduced(inside);
        paintName(g, area.removeFromBottom(nameHeight).withTrimmedTop(4.0f), isChosen);
        paintButtons(g, area.removeFromBottom(10.0f));
        area.removeFromBottom(5.0f);
        paintNotes(g, area);
    }

    // Two rows of notes, the higher ones below, each on the key of another instrument.
    void paintNotes(juce::Graphics& g, juce::Rectangle<float> area) const
    {
        constexpr std::array<std::array<int, 4>, 2> semitones{{{4, 16, 28, 40}, {33, 45, 57, 69}}};
        const auto rowHeight = area.getHeight() / static_cast<float>(semitones.size());
        for (const auto& notes : semitones) {
            auto slots = area.removeFromTop(rowHeight);
            const auto slotWidth = slots.getWidth() / static_cast<float>(notes.size());
            for (const auto semitone : notes) {
                const auto key = slots.removeFromLeft(slotWidth).reduced(1.5f, 1.0f);
                g.setColour(palette.instrumentColour(1 + semitone * 7 % 33));
                g.fillRoundedRectangle(key, 4.0f);
                g.setColour(palette.noteFill(Pitch{Pitch::lowest + semitone}));
                g.fillRoundedRectangle(key.reduced(2.0f, 1.5f).withTrimmedBottom(3.0f), 3.0f);
            }
        }
    }

    // One that is lit and one that is not.
    void paintButtons(juce::Graphics& g, juce::Rectangle<float> area) const
    {
        const auto width = area.getWidth() / 3;
        const auto lit = area.removeFromLeft(width).reduced(1.5f, 0.5f);
        const auto unlit = area.removeFromLeft(width).reduced(1.5f, 0.5f);
        g.setColour(skin().active);
        g.fillRoundedRectangle(lit, 3.0f);
        g.setColour(skin().control);
        g.fillRoundedRectangle(unlit, 3.0f);
        g.setColour(skin().outline);
        g.drawRoundedRectangle(unlit, 3.0f, 1.0f);
    }

    // The chosen one has a tick, for eyes that cannot tell its edge from the others.
    void paintName(juce::Graphics& g, juce::Rectangle<float> area, bool isChosen) const
    {
        constexpr float tickSize = 11.0f, besideTick = 6.0f;
        const auto font = isChosen ? look::font::body().boldened() : look::font::body();
        const auto nameWidth = juce::GlyphArrangement::getStringWidth(font, getName());
        g.setColour(skin().text);
        g.setFont(font);
        auto place = area.withSizeKeepingCentre(
            std::min(area.getWidth(), std::ceil(nameWidth) + 1 + (isChosen ? tickSize + besideTick : 0)),
            area.getHeight());
        if (isChosen) {
            const auto tick = getLookAndFeel().getTickShape(1.0f);
            const auto tickPlace = place.removeFromLeft(tickSize).withSizeKeepingCentre(tickSize, tickSize);
            g.fillPath(tick, tick.getTransformToScaleToFit(tickPlace, true));
            place.removeFromLeft(besideTick);
        }
        g.drawText(getName(), place, juce::Justification::centredLeft);
    }

    const look::Palette palette;
};

// Below the cards. When a file could not be opened, it says so instead.
class SkinSettings::Note final : public juce::Component, public juce::SettableTooltipClient {
public:
    void show(const std::vector<OwnSkins::NotOpened>& notOpened)
    {
        isWarning = !notOpened.empty();
        if (!isWarning)
            text = "Pictures of songs and the covers of MP3 files get these colours too.";
        else if (notOpened.size() == 1)
            text = notOpened.front().file + " was not opened. " + notOpened.front().reason;
        else
            text = juce::String{notOpened.size()} + " files in the folder Skins were not opened.";
        juce::StringArray lines;
        for (const auto& [file, reason] : notOpened)
            lines.add(file + ": " + reason);
        setTitle(text);
        setTooltip(lines.joinIntoString("\n"));
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto area = getLocalBounds();
        g.setColour(isWarning ? look::colour::warning : look::colour::textQuiet);
        if (isWarning) {
            constexpr int sign = look::size::warningSign;
            look::drawWarningSign(g, area.removeFromLeft(sign).withSizeKeepingCentre(sign, sign).toFloat());
            area.removeFromLeft(look::size::gap);
        }
        g.setFont(look::font::label());
        g.drawText(text, area, juce::Justification::centredLeft);
    }

private:
    juce::String text;
    bool isWarning = false;
};

SkinSettings::SkinSettings(juce::PropertySet& appSettings, OwnSkins& skinsOnDisk)
    : settings(appSettings), ownSkins(skinsOnDisk), note(std::make_unique<Note>())
{
    for (const auto& skin : look::readyMadeSkins())
        addCard(
            std::make_unique<Card>(skin, "", [this, &skin] { look::choose(skin, settings, *getTopLevelComponent()); }));
    rowInView.setViewedComponent(&row, false);
    rowInView.setWantsKeyboardFocus(false); // The cards have it, and the row follows them.
    rowInView.setScrollBarsShown(false, true);
    rowInView.setScrollBarThickness(scrollBarHeight);
    rowInView.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::nonHover);
    addAndMakeVisible(rowInView);
    addAndMakeVisible(*note);

    ownSkins.changes.addChangeListener(this);
    showOwnSkins();
    ownSkins.lookAgain();
}

SkinSettings::~SkinSettings()
{
    ownSkins.changes.removeChangeListener(this);
}

void SkinSettings::addCard(std::unique_ptr<Card> newCard)
{
    auto* card = cards.add(std::move(newCard));
    card->onKeyboardFocus = [this, card] { scrollTo(*card); };
    card->onEveryClick = [this] { showChosen(); };
    row.addAndMakeVisible(card);
}

void SkinSettings::showOwnSkins()
{
    cards.removeLast(cards.size() - static_cast<int>(look::readyMadeSkins().size()));
    const auto addOwn = [this](const look::OwnSkin& skin, const juce::String& remark) {
        addCard(std::make_unique<Card>(look::NamedSkin{skin.name, skinOf(skin)}, remark,
                                       [this, skin] { look::choose(skin, settings, *getTopLevelComponent()); }));
    };
    const auto chosen = look::chosenOwnSkin(settings);
    auto isInList = !chosen;
    for (const auto& kept : ownSkins.all()) {
        addOwn(kept.skin,
               kept.report.newer ? "\nIt was made with a newer version, and some of it is missing here." : "");
        isInList = isInList || kept.skin.name == chosen->name;
    }
    if (!isInList) // Its file has gone, or the app is still reading. It has these colours all the same.
        addOwn(*chosen, {});
    note->show(ownSkins.notOpened());
    showChosen();
    placeCards();
}

void SkinSettings::showChosen()
{
    const auto chosen = look::chosenSkin(settings).name;
    for (auto* card : cards)
        card->setToggleState(card->getName() == chosen, juce::dontSendNotification);
}

void SkinSettings::placeCards()
{
    row.setSize(cards.size() * (cardWidth + gapBetweenCards) - gapBetweenCards, cardHeight);
    auto area = row.getLocalBounds();
    for (auto* card : cards) {
        card->setBounds(area.removeFromLeft(cardWidth));
        area.removeFromLeft(gapBetweenCards);
    }
    for (const auto* card : cards)
        if (card->getToggleState())
            scrollTo(*card);
}

void SkinSettings::scrollTo(const juce::Component& card)
{
    const auto place = card.getBounds();
    const auto view = rowInView.getViewArea();
    const auto furthest = place.getX(), least = place.getRight() - view.getWidth();
    rowInView.setViewPosition(juce::jlimit(least, std::max(least, furthest), view.getX()), 0);
}

void SkinSettings::resized()
{
    auto area = getLocalBounds().reduced(spaceAround, 0).withTrimmedTop(spaceAboveCards);
    rowInView.setBounds(area.removeFromTop(cardHeight + spaceAboveScrollBar + scrollBarHeight));
    note->setBounds(area.withTrimmedTop(spaceAboveNote).removeFromTop(noteHeight));
    placeCards();
}

} // namespace iconsequence
