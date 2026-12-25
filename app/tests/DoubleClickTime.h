#pragma once

#include "app.h"

namespace iconsequence::test {

// Another double-click time for one test. The whole program shares it, so the old one comes back, also after a failure.
class DoubleClickTime {
public:
    explicit DoubleClickTime(int milliseconds) { juce::MouseEvent::setDoubleClickTimeout(milliseconds); }
    ~DoubleClickTime() { juce::MouseEvent::setDoubleClickTimeout(before); }

    DoubleClickTime(const DoubleClickTime&) = delete;
    DoubleClickTime& operator=(const DoubleClickTime&) = delete;

private:
    const int before = juce::MouseEvent::getDoubleClickTimeout();
};

} // namespace iconsequence::test
