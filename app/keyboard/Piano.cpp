#include "Piano.h"

#include <algorithm>

namespace iconsequence {

namespace {
constexpr int firstShownAtStart = 48; // C-1, so that C-2, middle C, begins the right half.
} // namespace

Piano::Piano(const KeyLayout& layoutOfKeys) : layout(&layoutOfKeys), first(layout->nearestStart(firstShownAtStart))
{
    setTitle("Piano keys");
    setOpaque(true);
}

void Piano::setLayout(const KeyLayout& wanted)
{
    if (layout == &wanted)
        return;
    while (!pressed.empty())
        touch(pressed.begin()->first, std::nullopt);
    layout = &wanted;
    first = layout->nearestStart(first.value());
    repaint();
}

void Piano::showFrom(int pitch)
{
    const Pitch wanted = layout->nearestStart(pitch);
    if (std::exchange(first, wanted) != wanted)
        repaint();
}

void Piano::showLetters(std::vector<ComputerKey> wanted)
{
    if (std::exchange(letters, std::move(wanted)) != letters)
        repaint();
}

void Piano::touch(int finger, std::optional<Key> key)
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
    touch(event.source.getIndex(), layout->keyAt(event.position, first, getLocalBounds().toFloat()));
}

void Piano::mouseUp(const juce::MouseEvent& event)
{
    touch(event.source.getIndex(), std::nullopt);
}

KeyState Piano::stateOf(Key key) const
{
    const auto letter = std::ranges::find(letters, std::optional(key), &ComputerKey::plays);
    return {.isDown = std::ranges::any_of(pressed, [key](const auto& finger) { return finger.second == key; }),
            .letter = letter != letters.end() ? letter->label : juce::String{}};
}

void Piano::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::page);
    layout->paint(g, first, getLocalBounds().toFloat(), [this](Key key) { return stateOf(key); });
}

} // namespace iconsequence
