#pragma once

#include "../app.h"

namespace iconsequence {

/// Tells whether a press on a button that changes or throws something away was meant.
///
/// It was when the warning or the question had been there for half a second when the press began. A press that comes
/// earlier can be meant for what stood there before, and starts the wait again, so that a run of clicks never counts.
/// After a press on this button, the wait is as long as a double click if that is longer, a second at most. Works for
/// the mouse, keys and screen readers. While the mouse holds the button, every click belongs to the press that began
/// first.
///
/// A click leaves the keyboard focus where it is. Otherwise Return would press this button after a click that did not
/// count.
///
/// Must go before its button does.
class DeliberatePress final : private juce::MouseListener,
                              private juce::Button::Listener,
                              private juce::FocusChangeListener {
public:
    explicit DeliberatePress(juce::Button&);
    ~DeliberatePress() override;

    /// Call it whenever the button starts to warn about something, or about something else. A press that has already
    /// begun does not count for that.
    void warningAppears();

    /// Call it after warningAppears() when the button may have had the keyboard focus before, so that Return does not
    /// answer what nobody has gone to. If the button has the focus, or gets it back later together with the window, the
    /// focus goes to this part, unless somebody has gone to the button since. The part must live as long as this.
    void moveOldFocusTo(juce::Component& part);

    /// Call it for a press that never reached the button, because it was meant for what stood there before. It starts
    /// the wait again, like one that came too early.
    void pressWasLost();

    /// Call it when the window of the app is in front again. It is as if a press was lost on every such button: what
    /// comes now can be meant for the other window, and a key can still be held since before.
    static void windowCameBack();

    /// For the button's onClick, once for each click.
    bool wasMeant();

    /// Called when a press on this button came too early. Where several buttons wait, call pressWasLost() for all of
    /// them here, or the next press could go to another one that counts already.
    std::function<void()> onEarlyPress;

    /// The clock for all of this. The tests have one of their own, or a busy computer would decide what was meant.
    static inline double (*millisecondsNow)() = juce::Time::getMillisecondCounterHiRes;

private:
    void moveOldFocus();
    void begin();
    void waitFor(int milliseconds);
    static int waitAfterPress();
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void buttonClicked(juce::Button*) override {}
    void buttonStateChanged(juce::Button*) override;
    void globalFocusChanged(juce::Component*) override;

    static inline std::vector<DeliberatePress*> all; // For the screen's thread only, as is everything here.

    juce::Button& button;
    double countsFrom = 0; // In JUCE's milliseconds, as is the next one.
    std::optional<double> pressedAt; // The last press, whether it counted or not.
    std::optional<bool> isMeant; // The press that has begun, until it has ended. Nothing when nobody saw one begin.
    bool isHeldByMouse = false;
    juce::Component* partForOldFocus = nullptr; // While the button warns.
    bool hasBeenGoneTo = false; // With the keyboard or by a screen reader, since the button warns and until they leave.
    bool isFocusElsewhere = false; // On another part, not nowhere.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DeliberatePress)
};

} // namespace iconsequence
