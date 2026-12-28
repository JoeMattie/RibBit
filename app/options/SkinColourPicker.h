#pragma once

#include "../controls/ColourSliders.h"
#include "../look/OwnSkin.h"

namespace iconsequence {

// Changes one colour of a skin, in a drawer under its field. The app shows it at once. Escape takes back a drag.
class SkinColourPicker final : public juce::Component {
public:
    using Picked = std::optional<juce::Colour> look::OwnSkin::*;

    SkinColourPicker(const juce::String& name, Picked, const look::OwnSkin&,
                     std::function<void(const look::OwnSkin&)> change);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void choose(std::optional<juce::Colour>);
    void refresh();

    const juce::String name;
    const Picked picked;
    look::OwnSkin skin;
    const std::function<void(const look::OwnSkin&)> changeSkin;

    ColourMix mix, mixBefore;
    std::optional<juce::Colour> colourBefore; // The last two are from before the drag.
    ColourSliders sliders;
    juce::TextButton randomize{"Randomize"};
    juce::TextButton reset{"Reset to default"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SkinColourPicker)
};

} // namespace iconsequence
