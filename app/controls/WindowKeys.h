#pragma once

#include "../keyboard/ComputerKeyboard.h"

#include <map>

namespace iconsequence {

/// The computer's keyboard, for an area that wants keys wherever the focus is in its window.
///
/// Text fields still get their keys first. A key that is held down goes to onDown once, however often it repeats. If
/// its press was a shortcut or went to a text field, onDown gets it only after it has gone up and is pressed again.
class WindowKeys final : public juce::KeyListener, private juce::ComponentListener, private juce::Timer {
public:
    explicit WindowKeys(juce::Component& areaInTheWindow);
    ~WindowKeys() override;

    std::function<bool(const juce::KeyPress&)> onDown; ///< Returns whether it used the key.
    std::function<void(int keyCode)> onRepeat;         ///< The system repeats a key that onDown used.
    std::function<void(int keyCode)> onUp;             ///< Only for keys that onDown used.
    std::function<void()> onRelease;                   ///< Some key went up, whether onDown used it or not.

    /// Ends every key that is held. Its repeats do not count until it has gone up and is pressed again. Returns whether
    /// a key was held.
    bool letGoOfAll();
    /// Whether a key that onDown used is still held.
    bool hasHeld() const;

    /// Whether the window has the keys, or there is none, as in some tests.
    bool isInFront() const;

    /// For tests, which have no real keys.
    std::function<bool(int keyCode)> isKeyDown = juce::KeyPress::isKeyCurrentlyDown;
    std::function<bool()> isRepeat = [] { return isRepeatOfHeldKey().value_or(false); };

    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    bool keyStateChanged(bool isPress, juce::Component*) override;

private:
    struct Press {
        bool counts = true; ///< Until letGoOfAll().
        /// The system can know a key by another name than JUCE, and then it always says that it is up. Such a key is
        /// down until a release is reported.
        bool wasSeenDown = false;
    };

    void componentParentHierarchyChanged(juce::Component&) override;
    void timerCallback() override { forgetReleasedKeys(false); }
    void forgetReleasedKeys(bool hasRelease);
    void listenTo(juce::Component* newWindow);

    juce::Component& area;
    juce::Component::SafePointer<juce::Component> window;
    std::map<int, Press> pressed; // By key code, until the key is up.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WindowKeys)
};

} // namespace iconsequence
