#include "EffectBar.h"
#include "EffectSettings.h"

namespace iconsequence::mixer {

namespace {
/// Nothing at the end of its rack. The buttons beside the shelf lead to the others.
std::optional<int> nextInRack(int place, int direction)
{
    const int next = place + direction;
    return isPlaceOfEffect(next) && rackOf(next) == rackOf(place) ? std::optional{next} : std::nullopt;
}
} // namespace

EffectBar::NameButton::NameButton() : Button({}) {}

void EffectBar::NameButton::show(int newPlace, const Effect& effect)
{
    const auto* found = kindOf(effect);
    const juce::String newKind = found != nullptr ? found->name : "";
    const auto newName = shortNameOfPlace(newPlace);
    if (newName == place && newKind == kind)
        return;
    place = newName;
    isLongPlace = rowOfGroup(rackOf(newPlace)).has_value();
    kind = newKind;
    shortKind = shortNameOf(effect);
    const auto wholeName = nameOfPlace(newPlace);
    setTitle("Effect: " + wholeName + " " + (kind.isEmpty() ? "empty" : kind));
    setTooltip("The effect that you touched last. Press to bring " + wholeName + " into view.");
    repaint();
}

void EffectBar::NameButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
    constexpr int between = 8;
    const auto light = isLongPlace ? look::font::label() : look::font::body(), strong = light.boldened();
    const auto widthIn = [](const juce::Font& font, const juce::String& text) {
        return juce::GlyphArrangement::getStringWidthInt(font, text) + 1;
    };
    const int widthOfPlace = widthIn(strong, place);
    const bool isRoom = widthOfPlace + between + widthIn(light, kind) <= getWidth() - between;
    const auto word = kind.isEmpty() ? juce::String("Empty") : isRoom ? kind : shortKind;
    const int widthOfWord = widthIn(light, word);
    auto words = getLocalBounds().withSizeKeepingCentre(widthOfPlace + between + widthOfWord, getHeight());
    g.setColour(look::colour::text);
    g.setFont(strong);
    g.drawText(place, words.removeFromLeft(widthOfPlace), juce::Justification::centredLeft, false);
    g.setColour(kind.isEmpty() ? look::colour::textQuiet : look::colour::text);
    g.setFont(light);
    g.drawText(word, words.withTrimmedLeft(between), juce::Justification::centredLeft, false);
}

EffectBar::EffectBar(PanelHost& panels) : hotkeys(panels)
{
    setTitle("Effect");
    setFocusContainerType(FocusContainerType::focusContainer);
    previous.onClick = [this] { step(*before); };
    name.onClick = [this] { onGoTo(shown); };
    next.onClick = [this] { step(*after); };
    for (auto* button : std::initializer_list<juce::Button*>{&previous, &name, &next})
        addAndMakeVisible(button);
    addAndMakeVisible(hotkeys);
}

// The keyboard stays on the arrow, so a screen reader would not say where it led.
void EffectBar::step(int place)
{
    onGoTo(place);
    juce::AccessibilityHandler::postAnnouncement(name.getTitle(),
                                                 juce::AccessibilityHandler::AnnouncementPriority::medium);
}

void EffectBar::show(const Song& song, int place)
{
    shown = place;
    name.show(place, effectIn(song, place));
    before = nextInRack(place, -1);
    after = nextInRack(place, 1);
    allow(previous, before.has_value());
    allow(next, after.has_value());
}

// JUCE takes the keyboard from a button that goes gray and gives it to nobody.
void EffectBar::allow(ArrowButton& arrow, bool isThereOne)
{
    if (!isThereOne && arrow.hasKeyboardFocus(false))
        name.grabKeyboardFocus();
    arrow.setEnabled(isThereOne);
}

void EffectBar::resized()
{
    constexpr int nameWidth = 136, gapInGroup = 4, ofThisEffect = 326; // Where the rest of the row begins.
    auto area = getLocalBounds();
    const auto place = [&area](juce::Component& part, int width) {
        part.setBounds(area.removeFromLeft(width));
        area.removeFromLeft(gapInGroup);
    };
    place(previous, look::size::touchTarget);
    place(name, nameWidth);
    place(next, look::size::touchTarget);
    hotkeys.setBounds(getLocalBounds().withX(ofThisEffect - KeysField::width).withWidth(KeysField::width));
}

} // namespace iconsequence::mixer
