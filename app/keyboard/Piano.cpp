#include "Piano.h"

#include <algorithm>

namespace iconsequence {

namespace {
constexpr int firstShownAtStart = 48; // C-1, so that C-2, middle C, begins the right half.

/// JUCE counts the fingers on a touch screen from 0, and that is also the number of the mouse.
int fingerOf(const juce::MouseEvent& event)
{
    return event.source.isTouch() ? 1 + event.source.getIndex() : 0;
}
} // namespace

Piano::Piano(const KeyLayout& layoutOfKeys) : layout(&layoutOfKeys), first(layout->nearestStart(firstShownAtStart))
{
    setTitle("Piano keys");
    setOpaque(true);
}

bool Piano::setLayout(const KeyLayout& wanted)
{
    if (layout == &wanted)
        return false;
    letGoOfAll();
    layout = &wanted;
    first = layout->nearestStart(first.value());
    repaint();
    return true;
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
    const auto down = pressed.find(finger);
    const bool isSilent = down != pressed.end() && !down->second;
    const auto before = down == pressed.end() ? std::nullopt : down->second;
    if (isSilent || before == key)
        return;
    const bool sounds = !onTouch || onTouch(finger, key);
    if (key)
        pressed.insert_or_assign(finger, sounds ? key : std::nullopt);
    else
        pressed.erase(finger);
    repaint();
}

void Piano::lift(int finger)
{
    touch(finger, std::nullopt);
    pressed.erase(finger);
}

void Piano::letGoOfAll()
{
    for (auto& [finger, key] : pressed)
        if (std::exchange(key, std::nullopt) && onTouch)
            onTouch(finger, std::nullopt);
    repaint();
}

void Piano::mouseDown(const juce::MouseEvent& event)
{
    lift(fingerOf(event)); // In case nobody said that it went up the last time.
    mouseDrag(event);
}

void Piano::mouseDrag(const juce::MouseEvent& event)
{
    touch(fingerOf(event), layout->keyAt(event.position, first, getLocalBounds().toFloat()));
}

void Piano::mouseUp(const juce::MouseEvent& event)
{
    lift(fingerOf(event));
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
