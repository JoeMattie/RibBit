#pragma once

#include "../app.h"

namespace iconsequence {

/// Tells whether a press on a button that throws something away was meant.
///
/// It was when the warning had been there for half a second when the press began. The second click of a double click,
/// or a key that is held, can meet a question that has only just come. Works for the mouse, keys and screen readers.
/// While the mouse holds the button, every click belongs to the press that began first.
///
/// Must go before its button does.
class DeliberatePress final : private juce::MouseListener, private juce::Button::Listener {
public:
    explicit DeliberatePress(juce::Button&);
    ~DeliberatePress() override;

    /// Call it whenever the button starts to warn about something, or about something else. A press that has already
    /// begun does not count for that.
    void warningAppears();

    /// For the button's onClick, once for each click.
    bool wasMeant();

private:
    bool hasWaitedLongEnough() const;
    void begin();
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void buttonClicked(juce::Button*) override {}
    void buttonStateChanged(juce::Button*) override;

    juce::Button& button;
    double warnsSince = 0;
    std::optional<bool> isMeant; // The press that has begun, until it has ended. Nothing when nobody saw one begin.
    bool isHeldByMouse = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DeliberatePress)
};

} // namespace iconsequence
