#pragma once

#include "app.h"

#include "../TimeGoesBy.h"

namespace iconsequence::test {

// Clicks that follow each other, each within the double-click time of the one before. The time in between goes by at
// once, but a busy machine can take long for the clicks themselves. The next one is then a new click for the app, and
// the test has to start again. It does so long before that.
class ClickRun {
public:
    static constexpr int doubleClick = 1000;

    // Call before every click but the first. False when it is too late.
    bool waitForNext(int pause)
    {
        letTimeGoBy(pause - sinceLast());
        const auto isInTime = sinceLast() < doubleClick / 2;
        last = juce::Time::getMillisecondCounter();
        return isInTime;
    }

private:
    int sinceLast() const { return static_cast<int>(juce::Time::getMillisecondCounter() - last); }

    juce::uint32 last = juce::Time::getMillisecondCounter();
};

// Remembers what the last press in the app reached.
struct LastPress final : juce::MouseListener {
    LastPress() { juce::Desktop::getInstance().addGlobalMouseListener(this); }
    ~LastPress() override { juce::Desktop::getInstance().removeGlobalMouseListener(this); }
    void mouseDown(const juce::MouseEvent& event) override { part = event.eventComponent; }

    juce::Component::SafePointer<juce::Component> part;
};

} // namespace iconsequence::test
