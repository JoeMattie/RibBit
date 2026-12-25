#pragma once

namespace iconsequence {

// Whether this moment, in JUCE's milliseconds, is so recent that a double click could still be going on.
bool isWithinDoubleClick(juce::uint32 moment);

// Knows what the last click or key was meant for.
//
// People click two or three times in a row, press Return twice and hold keys down. All of that is meant for what was
// there the first time. It must not reach what has come up in its place since: a question, a panel, or whatever was
// behind something that has closed.
class LastInput final : private juce::MouseListener, private juce::KeyListener, private juce::FocusChangeListener {
public:
    using FindQuestion = std::function<juce::Component*()>; // The one in front, or null.

    // Hears every click in the app, and every key before the part that has the focus can use it.
    LastInput(juce::Component& page, FindQuestion);
    ~LastInput() override;

    bool wasClick() const { return clicksBeforeKey != clicks(); }
    void keyCame(); // For those that come while nothing has the focus.

    // Call when a question has just taken the focus. JUCE tells about that a moment later, and a key can be faster.
    void followFocus() { listenTo(juce::Component::getCurrentlyFocusedComponent()); }

    // Whether a click on the page, here and now, would be a further one of a double or triple click on something else.
    bool wouldMissItsTarget(juce::Point<float> place) const;

private:
    static int clicks() { return juce::Desktop::getInstance().getMouseButtonClickCounter(); }
    bool isSameClick(juce::Point<float> place) const;
    bool isClickedPart(const juce::Component*) const;
    bool isRepeat(const juce::KeyPress&);
    bool isForOtherQuestion(const juce::KeyPress&);
    void listenTo(juce::Component*);
    void pressWasLost();
    void windowCameBack();

    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    bool keyStateChanged(bool isKeyDown, juce::Component*) override;
    void globalFocusChanged(juce::Component*) override;

    juce::Component& page;
    const FindQuestion findQuestion;
    juce::Component::SafePointer<juce::Component> focused;
    int clicksBeforeKey = 0;
    int heldKey = 0;
    juce::uint32 heldKeyCameAt = 0;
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
