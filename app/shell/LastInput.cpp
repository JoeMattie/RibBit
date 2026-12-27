#include "LastInput.h"
#include "../controls/DeliberatePress.h"
#include "../files/QuestionBox.h"
#include "KeyRepeat.h"
#include "RefusedClicks.h"

namespace iconsequence {

namespace {
// What a click would reach if the page took it, and which child of the page that is in.
struct Target {
    juce::Component* part;
    juce::Component* area;
};

Target targetAt(juce::Component& page, juce::Point<float> place)
{
    for (int index = page.getNumChildComponents(); --index >= 0;) {
        auto* area = page.getChildComponent(index);
        if (auto* part = area->getComponentAt(area->getLocalPoint(&page, place)))
            return {part, area};
    }
    return {&page, nullptr};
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
    constexpr int millisecondsBetweenLooks = 100;
    startTimer(millisecondsBetweenLooks); // Not only for a question. A button on the page can warn as well.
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
    if (!isSameClick(place))
        return false;
    auto* area = targetAt(page, place).area;
    // It can come up right beside the clicked part.
    const auto isNew = area != nullptr && std::ranges::none_of(areasThen, [area](const auto& then) {
        return then.getComponent() == area;
    });
    return isNew || !isClickedPart(targetAt(page, *clickedPlace).part);
}

// Also what has opened inside the clicked part, such as the field in which a number is typed. It expects the second
// click. Everything is inside the page, so that does not count.
bool LastInput::isClickedPart(const juce::Component* part) const
{
    const auto* clicked = clickedPart.getComponent();
    return part == clicked || (clicked != &page && clicked != nullptr && clicked->isParentOf(part));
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
    pressCame();
    returnedAt.reset();
    const auto place = event.getEventRelativeTo(&page).position;
    if (dynamic_cast<RefusedClicks*>(event.eventComponent) != nullptr) {
        // An answer can throw work away, so a question waits until the clicking ends. Any other button would seem dead.
        if (findQuestion() != nullptr && isSameClick(place))
            clickedAt = juce::Time::getMillisecondCounter();
        pressWasLost();
        return;
    }
    const auto goesOn = isSameClick(place) && targetAt(page, *clickedPlace).part == event.eventComponent;
    if (!goesOn) {
        clickedPlace = place;
        clickedPart = event.eventComponent;
        areasThen.assign(page.getChildren().begin(), page.getChildren().end());
    }
    clickedAt = juce::Time::getMillisecondCounter();
}

// It can take a while to build what the click has opened.
void LastInput::mouseUp(const juce::MouseEvent& event)
{
    if (isClickedPart(event.eventComponent))
        clickedAt = juce::Time::getMillisecondCounter();
}

// The question in front never sees this press. Without knowing of it, an answer could take the next one of an uneven run.
void LastInput::pressWasLost()
{
    if (auto* question = dynamic_cast<QuestionBox*>(findQuestion()))
        question->pressWasLost();
}

// The window behind others, and in front again

void LastInput::questionCame()
{
    followFocus(); // JUCE tells about it a moment later, and a key can be faster.
    lookForWindow();
}

// What JUCE tells about the focus is not enough. A question that comes while another program is in front asks for the
// focus, and JUCE can tell of that as if the window were back. When no part has the focus, JUCE may tell nothing.
void LastInput::lookForWindow()
{
    const auto* window = page.getPeer();
    if (!isAppInFront())
        windowWentBehind();
    else if (window != nullptr && window->isFocused())
        windowCameBack();
}

// This click or key can be what brings the window back, and nobody has told us yet.
void LastInput::pressCame()
{
    if (!isAppInFront())
        windowWentBehind();
    windowCameBack();
}

void LastInput::windowWentBehind()
{
    heldKey = 0; // The other window gets the release.
    isOtherWindowInFront = true;
}

void LastInput::windowCameBack()
{
    if (!std::exchange(isOtherWindowInFront, false))
        return;
    DeliberatePress::windowCameBack();
    if (auto* question = dynamic_cast<QuestionBox*>(findQuestion()))
        question->windowCameBack();
}

// Keys

void LastInput::keyCame()
{
    pressCame();
    clicksBeforeKey = clicks();
    clickedPlace.reset();
}

bool LastInput::keyCameToNobody(const juce::KeyPress& key)
{
    const auto isHeldEscape = isRepeat(key) && key.isKeyCode(juce::KeyPress::escapeKey);
    if (!isHeldEscape)
        keyCame();
    return isHeldEscape;
}

// A list that is open takes Escape for itself, and so does a window of the system, so nobody has told us of it. It
// repeats a moment after that has closed, but no system repeats a key before the second look. The first one does not
// count: Windows says that a key is down before we get it.
void LastInput::lookForHeldEscape()
{
    const auto wasDown = std::exchange(wasEscapeDown, isEscapeDown());
    if (wasDown && wasEscapeDown) {
        heldKey = juce::KeyPress::escapeKey;
        heldKeyCameAt = juce::Time::getMillisecondCounter();
    } else if (wasDown && heldKey == juce::KeyPress::escapeKey) {
        heldKey = 0; // Another window can have had the release.
    }
}

bool LastInput::keyPressed(const juce::KeyPress& key, juce::Component* part)
{
    const auto isForBehind = isForPartBehind(key, *part); // First, because the part can go when the focus moves.
    const auto isHeld = isRepeat(key);
    if (!isHeld)
        keyCame();
    const auto isForOther = isForOtherQuestion(key);
    const auto isAnswer = key.isKeyCode(juce::KeyPress::returnKey) || key.isKeyCode(juce::KeyPress::escapeKey);
    const auto isLost = isAnswer && findQuestion() != nullptr && (isHeld || isForOther || isForBehind);
    if (isLost)
        pressWasLost();
    return isLost || (isHeld && key.isKeyCode(juce::KeyPress::escapeKey));
}

// Whether the key has not been released since the last time. JUCE does not say so, and another window can get the
// release. So this ends by itself after the longest time that the systems wait before a held key repeats.
bool LastInput::isRepeat(const juce::KeyPress& key)
{
    constexpr juce::uint32 longest = 2000;
    const auto now = juce::Time::getMillisecondCounter();
    const auto isSoon = now - std::exchange(heldKeyCameAt, now) < longest;
    const auto isSame = std::exchange(heldKey, key.getKeyCode()) == key.getKeyCode();
    return (isSame && isSoon) || systemRepeatsKey();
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

// When the window has just come back, the focus can still be behind the question for a moment. Return would press a
// button there. Escape goes on to the question.
bool LastInput::isForPartBehind(const juce::KeyPress& key, const juce::Component& part) const
{
    const auto* question = findQuestion();
    return question != nullptr && key.isKeyCode(juce::KeyPress::returnKey) && question != &part &&
           !question->isParentOf(&part);
}

void LastInput::keyWentUp()
{
    if (!juce::KeyPress::isKeyCurrentlyDown(heldKey))
        heldKey = 0;
}

void LastInput::globalFocusChanged(juce::Component* part)
{
    // It can also be a window of this program, such as the one for choosing a file.
    if (const auto* window = page.getPeer(); part == nullptr && window != nullptr && !window->isFocused())
        windowWentBehind();
    lookForWindow();
    followFocus();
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
