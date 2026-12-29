#include "EffectBar.h"

namespace iconsequence::mixer {

EffectBar::NameButton::NameButton() : Button({}) {}

void EffectBar::NameButton::show(const juce::String& number, const juce::String& effect)
{
    if (number == place && effect == kind)
        return;
    place = number;
    kind = effect;
    setTitle("Effect: " + place + " " + (kind.isEmpty() ? "empty" : kind));
    setTooltip("The effect that you touched last. Press to bring " + place + " into view.");
    repaint();
}

void EffectBar::NameButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    getLookAndFeel().drawButtonBackground(g, *this, look::colour::control, isHovered, isPressed);
    constexpr int between = 8;
    const auto word = kind.isEmpty() ? juce::String("Empty") : kind;
    const auto light = look::font::body(), strong = light.boldened();
    const int widthOfPlace = juce::GlyphArrangement::getStringWidthInt(strong, place) + 1;
    const int widthOfWord = juce::GlyphArrangement::getStringWidthInt(light, word) + 1;
    auto words = getLocalBounds().withSizeKeepingCentre(widthOfPlace + between + widthOfWord, getHeight());
    g.setColour(look::colour::text);
    g.setFont(strong);
    g.drawText(place, words.removeFromLeft(widthOfPlace), juce::Justification::centredLeft, false);
    g.setColour(kind.isEmpty() ? look::colour::textQuiet : look::colour::text);
    g.setFont(light);
    g.drawText(word, words.withTrimmedLeft(between), juce::Justification::centredLeft, false);
}

EffectBar::EffectBar()
{
    setTitle("Effect");
    setFocusContainerType(FocusContainerType::focusContainer);
    previous.onClick = [this] { onGoTo(shown - 1); };
    name.onClick = [this] { onGoTo(shown); };
    next.onClick = [this] { onGoTo(shown + 1); };
    previousPreset.onClick = [this] { onStepPreset(-1); };
    preset.onClick = [this] { onPreset(); };
    nextPreset.onClick = [this] { onStepPreset(1); };
    for (auto* button :
         std::initializer_list<juce::Button*>{&previous, &name, &next, &previousPreset, &preset, &nextPreset})
        addAndMakeVisible(button);
}

void EffectBar::show(int place, const Effect& effect, const PresetInUse& inUse, bool isListOpen)
{
    shown = place;
    const auto* kind = kindOf(effect);
    name.show("FX " + juce::String(place + 1), kind != nullptr ? kind->name : "");
    allow(previous, place > 0);
    allow(next, place < effectPlaceCount - 1);
    preset.showName(inUse.shownName(), isListOpen ? "Shows the effects again" : "Shows all presets to choose from");
    preset.setToggleState(isListOpen, juce::dontSendNotification);
    for (auto* button : std::initializer_list<juce::Button*>{&previousPreset, &preset, &nextPreset})
        allow(*button, kind != nullptr);
}

// JUCE takes the keyboard from a button that goes gray and gives it to nobody.
void EffectBar::allow(juce::Button& button, bool isThereOne)
{
    if (!isThereOne && button.hasKeyboardFocus(false))
        name.grabKeyboardFocus();
    button.setEnabled(isThereOne);
}

void EffectBar::resized()
{
    constexpr int nameWidth = 136, gapInGroup = 4, leftOfPreset = 326, presetWidth = 224;
    auto area = getLocalBounds();
    const auto place = [&area](juce::Component& part, int width) {
        part.setBounds(area.removeFromLeft(width));
        area.removeFromLeft(gapInGroup);
    };
    place(previous, look::size::touchTarget);
    place(name, nameWidth);
    place(next, look::size::touchTarget);
    area = getLocalBounds().withTrimmedLeft(leftOfPreset);
    place(previousPreset, look::size::touchTarget);
    place(preset, presetWidth);
    place(nextPreset, look::size::touchTarget);
}

} // namespace iconsequence::mixer
