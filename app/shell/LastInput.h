#pragma once

#include "../controls/EndedPress.h"
#include "../keyboard/ComputerKeyboard.h"

namespace iconsequence {

// Whether this moment, in JUCE's milliseconds, is so recent that a double click could still be going on.
bool isWithinDoubleClick(juce::uint32 moment);

// Knows what the last click or key was meant for.
//
// People click two or three times in a row, press Return twice and hold keys down. All of that is meant for what was
// there the first time. It must not reach what has come up in its place since: a question, a panel, or whatever was
// behind something that has closed.
class LastInput final : private juce::Button::Listener,
                        private juce::MouseListener,
                        private juce::KeyListener,
                        private juce::FocusChangeListener,
                        private juce::Timer {
public:
    using FindQuestion = std::function<juce::Component*()>; // The one in front, or null.

    // Whether this program is in front of all others. A test program never is, so the tests answer for it.
    static inline bool (*isAppInFront)() = [] { return juce::Process::isForegroundProcess(); };
    // The system also knows of a key that went down in a list or in a window of its own. Tests answer for this as well.
    static inline std::optional<bool> (*isRepeatForSystem)() = isRepeatOfHeldKey;

    // Hears every click in the app, and every key before the part that has the focus can use it. An Escape that is held
    // counts once, so that it never closes one thing and then the next.
    LastInput(juce::Component& page, FindQuestion);
    ~LastInput() override;

    std::function<void()> onReturn = [] {};

    bool wasClick() const { return clicksBeforeKey != clicks(); }
    // For keys that no part has used. Returns whether this one is an Escape that is still held.
    bool isHeldEscape(const juce::KeyPress&);
    void keyWentUp(); // Some key of the window, wherever the focus is.

    // Call right after the page has moved the focus. JUCE tells about it a moment later, and a held Escape that is
    // faster would close what it has just opened.
    void followFocus() { listenTo(juce::Component::getCurrentlyFocusedComponent()); }
    // Call when another song has come into view. A button or a key that is held was meant for what was there before, so
    // it does nothing more until its next press.
    void endPresses();
    // Call when a question has just come and has asked for the focus.
    void questionCame();
    // Call when a question has gone. The same goes for presses that are held then, and for a quick second Return.
    void questionWent();

    // Whether a click on the page, here and now, would be a further one of a double or triple click on something else.
    bool wouldMissItsTarget(juce::Point<float> place) const;

private:
    // One that began before endPresses().
    struct EndedPressOnButton {
        juce::Component::SafePointer<juce::Button> button;
        EndedPress press;
    };

    static int clicks() { return juce::Desktop::getInstance().getMouseButtonClickCounter(); }
    bool isSameClick(juce::Point<float> place) const;
    bool isClickedPart(const juce::Component*) const;
    void keyCame();
    bool isRepeat(const juce::KeyPress&);
    bool isForOtherQuestion(const juce::KeyPress&);
    bool isSecondAfterAnswer(const juce::KeyPress&);
    bool isForPartBehind(const juce::KeyPress&, const juce::Component&) const;
    void listenTo(juce::Component*);
    void pressWasLost();

    void lookForWindow();
    void pressCame();
    void windowWentBehind();
    void windowCameBack();

    void buttonClicked(juce::Button*) override {}
    void buttonStateChanged(juce::Button*) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    void globalFocusChanged(juce::Component*) override;
    void timerCallback() override { lookForWindow(); }

    juce::Component& page;
    const FindQuestion findQuestion;
    juce::Component::SafePointer<juce::Component> focused;
    int clicksBeforeKey = 0;
    int heldKey = 0;
    juce::uint32 heldKeyCameAt = 0;
    bool isHeldKeyOver = false; // Since endPresses(), or because it was a second one after an answer.
    std::vector<EndedPressOnButton> endedPresses;
    bool isOtherWindowInFront = false; // One of the system or of another program.

    // The first click of a run, and when the last one was that reached something or was lost on a question.
    std::optional<juce::Point<float>> clickedPlace;
    juce::Component::SafePointer<juce::Component> clickedPart;
    std::vector<juce::Component::SafePointer<juce::Component>> areasThen; // The children of the page.
    juce::uint32 clickedAt = 0;

    // The same for Return.
    std::optional<juce::uint32> returnedAt;
    juce::Component::SafePointer<juce::Component> questionAtReturn;

    bool wasPressOnQuestion = false;        // The last press of all was a key that can answer one.
    std::optional<juce::uint32> answeredAt; // When the last question has gone, if such a press came before.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LastInput)
};

} // namespace iconsequence
