#pragma once

#include "SoundExport.h"

namespace iconsequence {

// How far the export is, in the middle of the page, with Cancel. The Escape key cancels too. It names the tracks that
// are left out, so that nobody waits for a file that they do not want.
//
// At first the box itself has the focus and not Cancel. So a quick press of Space or Return cancels nothing.
class ExportBox final : public juce::Component, private juce::Timer {
public:
    explicit ExportBox(SoundExport&);

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    void visibilityChanged() override { takeFocus(); }
    void parentHierarchyChanged() override { takeFocus(); }

private:
    void takeFocus();
    void refresh();
    void timerCallback() override { refresh(); }
    juce::Rectangle<int> box() const;

    SoundExport& sound;
    double done; // What the bar shows.
    juce::ProgressBar bar{done};
    juce::Label percentage;
    juce::TextButton cancel{"Cancel"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ExportBox)
};

} // namespace iconsequence
