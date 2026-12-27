#pragma once

namespace iconsequence {

// Whether this moment, in JUCE's milliseconds, is so recent that a double click could still be going on.
bool isWithinDoubleClick(juce::uint32 moment);

// Knows what the last click or key was meant for.
//
// People click two or three times in a row, press Return twice and hold keys down. All of that is meant for what was
// there the first time. It must not reach what has come up in its place since: a question, a panel, or whatever was
// behind something that has closed.
class LastInput final : private juce::MouseListener,
                        private juce::KeyListener,
                        private juce::FocusChangeListener,
                        private juce::Timer {
public:
    using FindQuestion = std::function<juce::Component*()>; // The one in front, or null.

    // Whether this program is in front of all others. A test program never is, so the tests answer for it.
    static inline bool (*isAppInFront)() = [] { return juce::Process::isForegroundProcess(); };
    // Tests answer for this as well, or somebody at the keyboard would disturb them.
    static inline bool (*isEscapeDown)() = [] { return juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::escapeKey); };

    // Hears every click in the app, and every key before the part that has the focus can use it. An Escape that is held
    // counts once, so that it never closes one thing and then the next.
    LastInput(juce::Component& page, FindQuestion);
    ~LastInput() override;

    bool wasClick() const { return clicksBeforeKey != clicks(); }
    // For keys that come while nothing has the focus. Returns whether this one is an Escape that is still held.
    bool keyCameToNobody(const juce::KeyPress&);
    void keyWentUp(); // Some key of the window, wherever the focus is.

    // Call when a question has just come and has asked for the focus.
    void questionCame();

    // Whether a click on the page, here and now, would be a further one of a double or triple click on something else.
    bool wouldMissItsTarget(juce::Point<float> place) const;

private:
    static int clicks() { return juce::Desktop::getInstance().getMouseButtonClickCounter(); }
    bool isSameClick(juce::Point<float> place) const;
    bool isClickedPart(const juce::Component*) const;
    void keyCame();
    bool isRepeat(const juce::KeyPress&);
    void lookForHeldEscape();
    bool isForOtherQuestion(const juce::KeyPress&);
    bool isForPartBehind(const juce::KeyPress&, const juce::Component&) const;
    void followFocus() { listenTo(juce::Component::getCurrentlyFocusedComponent()); }
    void listenTo(juce::Component*);
    void pressWasLost();

    void lookForWindow();
    void pressCame();
    void windowWentBehind();
    void windowCameBack();

    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    void globalFocusChanged(juce::Component*) override;
    void timerCallback() override
    {
        lookForWindow();
        lookForHeldEscape();
    }

    juce::Component& page;
    const FindQuestion findQuestion;
    juce::Component::SafePointer<juce::Component> focused;
    int clicksBeforeKey = 0;
    int heldKey = 0;
    juce::uint32 heldKeyCameAt = 0;
    bool wasEscapeDown = false;
    bool isOtherWindowInFront = false; // One of the system or of another program.

    // The first click of a run, and when the last one was that reached something or was lost on a question.
    std::optional<juce::Point<float>> clickedPlace;
    juce::Component::SafePointer<juce::Component> clickedPart;
    std::vector<juce::Component::SafePointer<juce::Component>> areasThen; // The children of the page.
    juce::uint32 clickedAt = 0;

    // The same for Return.
    std::optional<juce::uint32> returnedAt;
    juce::Component::SafePointer<juce::Component> questionAtReturn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LastInput)
};

} // namespace iconsequence
