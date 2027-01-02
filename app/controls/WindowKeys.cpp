#include "WindowKeys.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace iconsequence {

WindowKeys::WindowKeys(juce::Component& areaInTheWindow) : area(areaInTheWindow)
{
    area.addComponentListener(this);
}

WindowKeys::~WindowKeys()
{
    listenTo(nullptr);
    area.removeComponentListener(this);
}

void WindowKeys::componentParentHierarchyChanged(juce::Component&)
{
    listenTo(area.getTopLevelComponent());
}

void WindowKeys::listenTo(juce::Component* newWindow)
{
    if (window == newWindow)
        return;
    if (window)
        window->removeKeyListener(this);
    window = newWindow;
    if (window)
        window->addKeyListener(this);
}

bool WindowKeys::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    constexpr int checksPerSecond = 30;
    const int code = key.getKeyCode();
    if (code == juce::KeyPress::tabKey)
        return onDown && onDown(key);
    if (const auto press = pressed.find(code); press != pressed.end()) {
        const bool counts = press->second.counts;
        const bool isShortcut = key.getModifiers().isAnyModifierKeyDown();
        if (counts && !isShortcut && onRepeat)
            onRepeat(code);
        return counts || !isShortcut;
    }
    // The press of this key was for others, such as the Z of an Undo. So its repeats are not for this area either.
    if (!onDown || isRepeat() || !onDown(key))
        return false;
    pressed.insert({code, {.wasSeenDown = isKeyDown(code)}});
    startTimerHz(checksPerSecond); // A release is not reported while another program is in front.
    return true;
}

bool WindowKeys::keyStateChanged(bool isPress, juce::Component*)
{
    if (!isPress && onRelease)
        onRelease();
    forgetReleasedKeys(!isPress);
    return false;
}

bool WindowKeys::letGoOfAll()
{
    std::vector<int> ended;
    for (auto& [code, press] : pressed)
        if (std::exchange(press.counts, false))
            ended.push_back(code);
    for (const int code : ended)
        if (onUp)
            onUp(code);
    return !ended.empty();
}

bool WindowKeys::hasHeld() const
{
    return std::ranges::any_of(pressed, [](const auto& key) { return key.second.counts; });
}

bool WindowKeys::isInFront() const
{
    const auto* peer = window != nullptr ? window->getPeer() : nullptr;
    return peer == nullptr || peer->isFocused();
}

void WindowKeys::forgetReleasedKeys(bool hasRelease)
{
    const bool isAway = !isInFront();
    if (isAway)
        letGoOfAll();
    std::vector<int> released;
    for (auto& [code, press] : pressed) {
        if (isKeyDown(code))
            press.wasSeenDown = true;
        else if (press.wasSeenDown || hasRelease || isAway)
            released.push_back(code);
    }
    for (const int code : released) {
        const bool counted = pressed.at(code).counts; // Letting go of one can let go of all.
        pressed.erase(code);
        if (counted && onUp)
            onUp(code);
    }
    if (pressed.empty())
        stopTimer();
}

} // namespace iconsequence
