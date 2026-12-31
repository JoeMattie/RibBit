#include "Piano.h"

#include <algorithm>
#include <limits>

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
    setMouseClickGrabsKeyboardFocus(false); // Otherwise JUCE can move focus to the Song button.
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

void Piano::touch(int finger, std::optional<Key> key, const KeyTouch& how)
{
    const auto down = fingers.find(finger);
    const Finger before = down != fingers.end() ? down->second : Finger{};
    const bool isSilent = down != fingers.end() && !before.holds;
    if (isSilent || before.isOn == key)
        return;
    const bool changes = before.holds != key; // Or it is back on the key that it has held all the time.
    const auto holds = changes && onTouch ? onTouch(finger, key, how) : key;
    if (key)
        fingers.insert_or_assign(finger, Finger{.isOn = key, .holds = holds});
    else
        fingers.erase(finger);
    repaint();
}

void Piano::lift(int finger, const KeyTouch& how)
{
    touch(finger, std::nullopt, how);
    fingers.erase(finger);
}

void Piano::silence(int finger)
{
    if (const auto down = fingers.find(finger); down != fingers.end())
        down->second.holds = std::nullopt;
    repaint();
}

void Piano::letGoOfAll()
{
    letGoOfAllBefore(std::numeric_limits<int>::max());
}

void Piano::letGoOfAllBefore(int firstKeptFinger)
{
    bool letGo = false;
    for (auto& [finger, now] : fingers)
        if (finger < firstKeptFinger && std::exchange(now.holds, std::nullopt)) {
            letGo = true;
            if (onTouch)
                onTouch(finger, std::nullopt, {});
        }
    if (letGo)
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

bool Piano::hasHeldKeys() const
{
    return std::ranges::any_of(fingers, [](const auto& finger) { return finger.second.holds.has_value(); });
}

KeyState Piano::stateOf(Key key) const
{
    const auto letter = std::ranges::find(letters, std::optional(key), &ComputerKey::plays);
    const auto shows = [this, key](const auto& one) {
        return one.second.holds && layout->keyThatShows(*one.second.holds, first) == key;
    };
    return {.isDown = std::ranges::any_of(fingers, shows),
            .letter = letter != letters.end() ? letter->label : juce::String{}};
}

void Piano::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::behindKeys);
    layout->paint(g, first, getLocalBounds().toFloat(), [this](Key key) { return stateOf(key); });
}

} // namespace iconsequence
