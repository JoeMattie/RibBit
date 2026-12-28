#pragma once

#include "../synth/AutomationText.h"
#include "Workspace.h"

namespace iconsequence {

/// What the automation note at the cursor changes: a list of controls with their new values. Each one can be taken out.
/// Without such a note, it says how to get one.
class NoteChanges final : public juce::Component {
public:
    explicit NoteChanges(Workspace&);

    void refresh();

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class Row;

    juce::String hint() const;
    void placeRows();

    Workspace& workspace;
    std::optional<AutomationNote> note; // As it is shown.
    std::vector<ChangeText> changes;    // The same in words. A drawn wave can get another name.
    juce::String shownHint;
    juce::Component list;
    juce::OwnedArray<Row> rows;
    juce::Viewport viewport;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NoteChanges)
};

} // namespace iconsequence
