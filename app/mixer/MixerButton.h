#pragma once

#include "../controls/ToolButton.h"
#include "EffectShelf.h"

namespace iconsequence {

struct AppContext;

/// The way to the mixer and back. It is lit for as long as the mixer is open, whatever closes it.
class MixerButton final : public ToolButton, private juce::ComponentListener {
public:
    explicit MixerButton(AppContext&);
    ~MixerButton() override;

private:
    void openOrClose();
    void componentBeingDeleted(juce::Component&) override;
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
    void paintFaders(juce::Graphics&) const;

    AppContext& context;
    juce::Component* mixer = nullptr; // While it is open. It belongs to the page.
    mixer::ShelfPositions shelfPositions;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerButton)
};

} // namespace iconsequence
