#include "EscapeWhileHeld.h"

namespace iconsequence {

EscapeWhileHeld::EscapeWhileHeld(juce::Component& heldControl, std::function<void()> action)
    : control(heldControl), onEscape(std::move(action))
{
}

EscapeWhileHeld::~EscapeWhileHeld()
{
    stopListening();
}

void EscapeWhileHeld::pressed()
{
    isHeld = true;
    listenTo(juce::Component::getCurrentlyFocusedComponent());
    juce::Desktop::getInstance().addFocusChangeListener(this);
}

void EscapeWhileHeld::released()
{
    isHeld = false;
    if (!isEscapeDown())
        stopListening();
}

// The part with the focus gets a key first, and a panel around it would close. What nothing takes comes to the whole
// window, also when no part has the focus. In both, the listener that came last is asked first.
void EscapeWhileHeld::listenTo(juce::Component* focused)
{
    for (auto& source : keySources)
        if (source != nullptr)
            source->removeKeyListener(this);
    keySources = {focused, control.getTopLevelComponent()};
    for (auto& source : keySources)
        if (source != nullptr)
            source->addKeyListener(this);
}

void EscapeWhileHeld::stopListening()
{
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    for (auto& source : keySources)
        if (source != nullptr)
            source->removeKeyListener(this);
    keySources = {};
}

bool EscapeWhileHeld::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    if (!key.isKeyCode(juce::KeyPress::escapeKey)) // Whatever is held beside it.
        return false;
    if (isHeld)
        onEscape();
    return true;
}

bool EscapeWhileHeld::keyStateChanged(bool, juce::Component*)
{
    if (!isHeld && !isEscapeDown())
        stopListening();
    return false;
}

} // namespace iconsequence
