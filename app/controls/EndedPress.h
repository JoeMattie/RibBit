#pragma once

namespace iconsequence {

/// A press by the mouse or a finger that does nothing more, because another song has come into view meanwhile.
struct EndedPress {
    juce::MouseInputSource source;
    juce::Time began = source.getLastMouseDownTime();

    bool isHeld() const { return source.isDragging() && isLatest(); }
    bool isLatest() const { return source.getLastMouseDownTime() == began; }
};

/// These presses on one button that repeats while it is held. JUCE asks the mouse and the fingers whether they still
/// hold it, so it goes on to click whatever state the button is given.
class EndedPresses {
public:
    void endAllOn(const juce::Component& button);
    /// As long as one of them is held, the button must not click. JUCE does not tell whose click it is.
    bool isAnyHeld() const;
    /// Call before JUCE hears of the release, so that it does not make a click of it.
    void letGo(juce::Button&, const juce::MouseInputSource&);

private:
    std::vector<EndedPress> presses;
};

} // namespace iconsequence
