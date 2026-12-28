#include "SkinSettings.h"
#include "../look/Skins.h"

namespace iconsequence {

namespace {
constexpr int cardWidth = 144, cardHeight = 108, gapBetweenCards = 12;
constexpr int spaceAround = 10, spaceAboveCards = 8, spaceAboveExplanation = 12, explanationHeight = 19;
constexpr int groupOfCards = 1;
} // namespace

// Its name, too, has the colours of the skin. So the way back can always be read, whatever skin the app has.
class SkinSettings::Card final : public juce::Button {
public:
    explicit Card(const look::NamedSkin& skin) : Button(skin.name), palette(skin.skin)
    {
        setTitle(skin.name);
        setTooltip("Gives the whole app these colours");
        setClickingTogglesState(true);
        setRadioGroupId(groupOfCards, juce::dontSendNotification);
        setMouseClickGrabsKeyboardFocus(false); // The ring of the focus would hide the edge of the chosen one.
    }

private:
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
        for (const auto& row : semitones) {
            auto slots = area.removeFromTop(rowHeight);
            const auto slotWidth = slots.getWidth() / static_cast<float>(row.size());
            for (const auto semitone : row) {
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

SkinSettings::SkinSettings(juce::PropertySet& settings)
{
    for (const auto& skin : look::readyMadeSkins()) {
        auto* card = cards.add(new Card(skin));
        card->setToggleState(skin.name == look::chosenSkin(settings).name, juce::dontSendNotification);
        card->onClick = [card, &skin, &settings] {
            if (card->getToggleState()) // The one that was chosen before is clicked too.
                look::choose(skin, settings, *card->getTopLevelComponent());
        };
        addAndMakeVisible(card);
    }
    explanation.setText("Pictures of songs and the covers of MP3 files get these colours too.",
                        juce::dontSendNotification);
    explanation.setFont(look::font::label());
    look::setColour(explanation, juce::Label::textColourId, &look::Skin::textQuiet);
    addAndMakeVisible(explanation);
}

SkinSettings::~SkinSettings() = default;

void SkinSettings::resized()
{
    auto area = getLocalBounds().reduced(spaceAround, 0).withTrimmedTop(spaceAboveCards);
    auto row = area.removeFromTop(cardHeight);
    for (auto* card : cards) {
        card->setBounds(row.removeFromLeft(cardWidth));
        row.removeFromLeft(gapBetweenCards);
    }
    explanation.setBounds(area.withTrimmedTop(spaceAboveExplanation).removeFromTop(explanationHeight));
}

} // namespace iconsequence
