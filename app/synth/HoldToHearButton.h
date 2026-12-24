#pragma once

#include "NotePreview.h"

namespace iconsequence {

// Sounds a note for as long as it is held down, by finger, mouse or the Return key.
//
// The note also ends when the button is hidden, switched off or deleted, and when the release got lost.
class HoldToHearButton final : public juce::TextButton, private juce::Timer {
public:
    explicit HoldToHearButton(NotePreview&);
    ~HoldToHearButton() override;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool isKeyDown) override;
    void focusLost(FocusChangeType) override;
    void visibilityChanged() override;
    void enablementChanged() override;
    void parentHierarchyChanged() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void press();
    void release();
    void releaseUnlessUsable();
    void timerCallback() override;

    NotePreview& preview;
    std::optional<juce::MouseInputSource> finger;
    bool isHeldByKey = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HoldToHearButton)
};

} // namespace iconsequence
