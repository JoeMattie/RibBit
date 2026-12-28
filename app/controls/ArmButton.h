#pragma once

#include "Workspace.h"

namespace iconsequence {

/// Arms the automation note at the cursor, and ends that again. From then on, a control that somebody moves goes into
/// the note. So it is large, says so in words, and has another shape than the round lamp of Record, which writes notes.
class ArmButton final : public juce::Button {
public:
    explicit ArmButton(Workspace&);

    void refresh();

private:
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    Workspace& workspace;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ArmButton)
};

} // namespace iconsequence
