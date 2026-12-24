#include "WindowKeys.h"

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
    if (held.contains(key.getKeyCode()))
        return true;
    if (!onDown || !onDown(key))
        return false;
    held.insert(key.getKeyCode());
    startTimerHz(checksPerSecond); // A release is not reported while another program is in front.
    return true;
}

bool WindowKeys::keyStateChanged(bool, juce::Component*)
{
    letGoOfReleasedKeys();
    return false;
}

void WindowKeys::letGoOfReleasedKeys()
{
    for (auto key = held.begin(); key != held.end();) {
        if (isKeyDown(*key)) {
            ++key;
            continue;
        }
        const int code = *key;
        key = held.erase(key);
        if (onUp)
            onUp(code);
    }
    if (held.empty())
        stopTimer();
}

} // namespace iconsequence
