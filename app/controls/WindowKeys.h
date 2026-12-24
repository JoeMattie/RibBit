#pragma once

#include <set>

namespace iconsequence {

/// The computer's keyboard, for an area that wants keys wherever the focus is in its window.
///
/// Text fields still get their keys first. A key that is held down is reported once, however often it repeats.
class WindowKeys final : public juce::KeyListener, private juce::ComponentListener, private juce::Timer {
public:
    explicit WindowKeys(juce::Component& areaInTheWindow);
    ~WindowKeys() override;

    std::function<bool(const juce::KeyPress&)> onDown; ///< Returns whether it used the key.
    std::function<void(int keyCode)> onUp;             ///< Only for keys that onDown used.

    /// For tests, which have no real keys.
    std::function<bool(int keyCode)> isKeyDown = juce::KeyPress::isKeyCurrentlyDown;

    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    bool keyStateChanged(bool isAnyKeyDown, juce::Component*) override;

private:
    void componentParentHierarchyChanged(juce::Component&) override;
    void timerCallback() override { letGoOfReleasedKeys(); }
    void letGoOfReleasedKeys();
    void listenTo(juce::Component* newWindow);

    juce::Component& area;
    juce::Component::SafePointer<juce::Component> window;
    std::set<int> held;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WindowKeys)
};

} // namespace iconsequence
