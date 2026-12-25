#include "LastInput.h"

namespace iconsequence {

namespace {
// What a click would reach if the page took it.
juce::Component* partAt(juce::Component& page, juce::Point<float> place)
{
    for (int index = page.getNumChildComponents(); --index >= 0;) {
        auto* child = page.getChildComponent(index);
        if (auto* part = child->getComponentAt(child->getLocalPoint(&page, place)))
            return part;
    }
    return &page;
}
} // namespace

bool isWithinDoubleClick(juce::uint32 moment)
{
    constexpr int longest = 1000; // The system's own time can be several seconds.
    const auto doubleClick = std::min(juce::MouseEvent::getDoubleClickTimeout(), longest);
    return juce::Time::getMillisecondCounter() - moment < static_cast<juce::uint32>(doubleClick);
}

LastInput::LastInput(juce::Component& pageToWatch, FindQuestion find) : page(pageToWatch), findQuestion(std::move(find))
{
    juce::Desktop::getInstance().addGlobalMouseListener(this); // Menus have windows of their own.
    juce::Desktop::getInstance().addFocusChangeListener(this);
}

LastInput::~LastInput()
{
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    juce::Desktop::getInstance().removeGlobalMouseListener(this);
    listenTo(nullptr);
}

// Clicks

bool LastInput::wouldMissItsTarget(juce::Point<float> place) const
{
    return isSameClick(place) && partAt(page, *clickedPlace) != clickedPart;
}

bool LastInput::isSameClick(juce::Point<float> place) const
{
    constexpr float sway = 25; // Of a finger, on the screen. A mouse moves less.
    if (!clickedPlace || !isWithinDoubleClick(clickedAt))
        return false;
    const auto scale = juce::Component::getApproximateScaleFactorForComponent(&page);
    return clickedPlace->getDistanceFrom(place) * scale < sway;
}

void LastInput::mouseDown(const juce::MouseEvent& event)
{
    returnedAt.reset();
    const auto place = event.getEventRelativeTo(&page).position;
    const auto isLost = event.eventComponent == page.getParentComponent(); // The page did not take it.
    if (isLost && !isSameClick(place))
        return;
    if (!isLost) {
        clickedPlace = place;
        clickedPart = event.eventComponent;
    }
    clickedAt = juce::Time::getMillisecondCounter();
}

// It can take a while to build what the click has opened.
void LastInput::mouseUp(const juce::MouseEvent& event)
{
    if (event.eventComponent == clickedPart)
        clickedAt = juce::Time::getMillisecondCounter();
}

// Keys

void LastInput::keyCame()
{
    clicksBeforeKey = clicks();
    clickedPlace.reset();
}

bool LastInput::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    const auto isHeld = isRepeat(key);
    if (!isHeld)
        keyCame();
    const auto isForOther = isForOtherQuestion(key);
    const auto isAnswer = key.isKeyCode(juce::KeyPress::returnKey) || key.isKeyCode(juce::KeyPress::escapeKey);
    return isAnswer && findQuestion() != nullptr && (isHeld || isForOther);
}

// Whether the key has not been released since the last time. JUCE does not say so, and another window can get the
// release. So this ends by itself after the longest time that the systems wait before a held key repeats.
bool LastInput::isRepeat(const juce::KeyPress& key)
{
    constexpr juce::uint32 longest = 2000;
    const auto now = juce::Time::getMillisecondCounter();
    const auto isSoon = now - std::exchange(heldKeyCameAt, now) < longest;
    return std::exchange(heldKey, key.getKeyCode()) == key.getKeyCode() && isSoon;
}

// Whether this is a second Return, and the first one has brought the question.
bool LastInput::isForOtherQuestion(const juce::KeyPress& key)
{
    if (!key.isKeyCode(juce::KeyPress::returnKey)) {
        returnedAt.reset();
        return false;
    }
    auto* question = findQuestion();
    const auto isOther = returnedAt && isWithinDoubleClick(*returnedAt) && questionAtReturn != question;
    returnedAt = juce::Time::getMillisecondCounter();
    if (!isOther)
        questionAtReturn = question;
    return isOther;
}

bool LastInput::keyStateChanged(bool, juce::Component*)
{
    if (!juce::KeyPress::isKeyCurrentlyDown(heldKey))
        heldKey = 0;
    return false;
}

void LastInput::listenTo(juce::Component* part)
{
    if (focused != nullptr)
        focused->removeKeyListener(this);
    focused = part;
    if (focused != nullptr)
        focused->addKeyListener(this);
}

} // namespace iconsequence
