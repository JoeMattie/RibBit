#pragma once

#include "Workspace.h"

namespace iconsequence {

/// What the workspace says, for a few seconds: that something is saved, or why something did not happen. The page has
/// it where no control is, so that nobody has to wait until it has gone. A press on it takes it away at once.
class ShortMessage final : public juce::Component, private Workspace::Listener, private juce::Timer {
public:
    explicit ShortMessage(Workspace&);
    ~ShortMessage() override;

    void paint(juce::Graphics&) override;

private:
    void messageToShow(const juce::String&) override;
    void messageToTakeBack(const juce::String&) override;
    void mouseDown(const juce::MouseEvent&) override { hide(); }
    void timerCallback() override { hide(); }
    void hide();

    Workspace& workspace;
    juce::String text;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ShortMessage)
};

} // namespace iconsequence
