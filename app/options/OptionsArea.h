#pragma once

#include "../controls/ToolButton.h"
#include "Toggles.h"

namespace iconsequence {

struct AppContext;

/// The square buttons in the drawer of the Options button: the editing toggles and the playhead style. Each shows its
/// state.
///
/// It makes itself as large as the table in Toggles.cpp needs.
class OptionsArea final : public juce::Component, private Toggles::Listener {
public:
    explicit OptionsArea(AppContext&);
    ~OptionsArea() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void togglesChanged() override;

    Toggles& toggles;
    juce::OwnedArray<ToolButton> squares; // In the order of toggleTable().
    ToolButton playhead;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OptionsArea)
};

} // namespace iconsequence
