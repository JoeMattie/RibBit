#pragma once

#include <array>

namespace iconsequence {

/// Gives Escape to one control from its press until the button or the finger is up, wherever the focus is. Nothing
/// else in the window gets the key then, so it closes no panel. A key that is still down after that belongs to the
/// control until it goes up, because it repeats.
class EscapeWhileHeld final : private juce::KeyListener, private juce::FocusChangeListener {
public:
    EscapeWhileHeld(juce::Component& control, std::function<void()> onEscape);
    ~EscapeWhileHeld() override;

    void pressed();
    void released();

    /// For tests, which have no real keys.
    static inline bool (*isEscapeDown)() = [] { return juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::escapeKey); };

private:
    void listenTo(juce::Component* focused);
    void stopListening();
    bool keyPressed(const juce::KeyPress&, juce::Component*) override;
    bool keyStateChanged(bool isKeyDown, juce::Component*) override;
    void globalFocusChanged(juce::Component* focused) override { listenTo(focused); }

    juce::Component& control;
    const std::function<void()> onEscape;
    bool isHeld = false;
    std::array<juce::Component::SafePointer<juce::Component>, 2> keySources;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EscapeWhileHeld)
};

} // namespace iconsequence
