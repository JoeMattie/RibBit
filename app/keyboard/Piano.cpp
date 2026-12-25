#include "Piano.h"

#include <algorithm>

namespace iconsequence {

namespace {
constexpr int firstShownAtStart = 48; // C-1, so that C-2, middle C, begins the right half.
} // namespace

Piano::Piano(const KeyLayout& layoutOfKeys) : layout(layoutOfKeys), first(layout.nearestStart(firstShownAtStart))
{
    setTitle("Piano keys");
    setOpaque(true);
}

void Piano::showFrom(int pitch)
{
    const Pitch wanted = layout.nearestStart(pitch);
    if (std::exchange(first, wanted) != wanted)
        repaint();
}

void Piano::showLetters(Pitch from, const juce::String& letters)
{
    firstLetterPitch = from.value();
    lettersOnKeys = letters;
    repaint();
}

void Piano::touch(int finger, std::optional<Pitch> key)
{
    const auto held = pressed.find(finger);
    const auto before = held == pressed.end() ? std::nullopt : std::optional(held->second);
    if (before == key)
        return;
    if (key)
        pressed.insert_or_assign(finger, *key);
    else
        pressed.erase(held);
    repaint();
    if (onTouch)
        onTouch(finger, key);
}

void Piano::mouseDrag(const juce::MouseEvent& event)
{
    touch(event.source.getIndex(), layout.keyAt(event.position, first, getLocalBounds().toFloat()));
}

void Piano::mouseUp(const juce::MouseEvent& event)
{
    touch(event.source.getIndex(), std::nullopt);
}

KeyState Piano::stateOf(Pitch pitch) const
{
    const int letter = pitch.value() - firstLetterPitch;
    return {.isDown = std::ranges::any_of(pressed, [pitch](const auto& finger) { return finger.second == pitch; }),
            .letter = letter >= 0 ? lettersOnKeys.substring(letter, letter + 1) : juce::String{}};
}

void Piano::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::page);
    layout.paint(g, first, getLocalBounds().toFloat(), [this](Pitch pitch) { return stateOf(pitch); });
}

} // namespace iconsequence
