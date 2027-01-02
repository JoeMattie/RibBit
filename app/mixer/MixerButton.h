#pragma once

#include "../controls/ToolButton.h"
#include "EffectShelf.h"

namespace iconsequence {

struct AppContext;
class MixerPanel;
class GridArea;

/// The way to the mixer and back. It is lit for as long as the mixer is open, whatever closes it.
class MixerButton final : public ViewButton, private juce::ComponentListener {
public:
    explicit MixerButton(AppContext&);
    ~MixerButton() override;
    ViewButton rack{"", "RACK", "RACK", "Show channel sends or return to the previous view"};
    ToolButton graph{juce::String::fromUTF8("∿"), "Graph", "Automation graph", "Show or hide automation curves"};
    void toggleGraph(GridArea&);
    bool showsRack() const;
    void refreshRack();

private:
    void openOrClose();
    void componentBeingDeleted(juce::Component&) override;
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    void paintFaders(juce::Graphics&) const;

    AppContext& context;
    MixerPanel* mixer = nullptr; // While it is open. It belongs to the page.
    mixer::ShelfPositions shelfPositions;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerButton)
};

} // namespace iconsequence
