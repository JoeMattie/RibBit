#include "SkinColourPicker.h"

namespace iconsequence {

SkinColourPicker::SkinColourPicker(const juce::String& nameOfColour, Picked itsPlace, const look::OwnSkin& changedSkin,
                                   std::function<void(const look::OwnSkin&)> change)
    : name(nameOfColour), picked(itsPlace), skin(changedSkin), changeSkin(std::move(change))
{
    setTitle(name);
    setFocusContainerType(FocusContainerType::focusContainer);
    sliders.onGrab = [this] {
        mixBefore = mix;
        colourBefore = skin.*picked;
    };
    sliders.onLetGo = [] {};
    sliders.onMove = [this](const ColourMix& wanted, bool) {
        mix = wanted; // First, because grey does not say which hue the slider shows.
        choose(mix.colour());
    };
    sliders.onTakeBack = [this] {
        mix = mixBefore;
        choose(colourBefore);
    };
    addAndMakeVisible(sliders);

    randomize.setTooltip("Takes any colour");
    reset.setTooltip("Takes the colour of the skin that this one was made from");
    randomize.onClick = [this] {
        const auto any = static_cast<juce::uint32>(juce::Random::getSystemRandom().nextInt(0x1000000));
        choose(juce::Colour{0xff000000 | any});
    };
    reset.onClick = [this] { choose(std::nullopt); };
    for (auto* button : {&randomize, &reset}) {
        button->setMouseClickGrabsKeyboardFocus(false);
        addAndMakeVisible(button);
    }
    refresh();
    constexpr int space = look::size::gap;
    setSize(sliders.getWidth() + 2 * space, sliders.getHeight() + look::size::touchTarget + 3 * space);
}

void SkinColourPicker::choose(std::optional<juce::Colour> wanted)
{
    skin.*picked = wanted;
    changeSkin(skin);
    refresh();
}

void SkinColourPicker::refresh()
{
    const auto colour = *(look::filledIn(skin).*picked);
    if (mix.colour() != colour)
        mix = ColourMix::of(colour, mix);
    sliders.show(mix);
    reset.setEnabled((skin.*picked).has_value());
}

void SkinColourPicker::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
    g.setColour(look::colour::text);
    g.setFont(look::font::body());
    g.drawText(name,
               getLocalBounds().reduced(2 * look::size::gap, look::size::gap).removeFromBottom(look::size::touchTarget),
               juce::Justification::centredLeft);
}

void SkinColourPicker::resized()
{
    constexpr int space = look::size::gap, widthOfRandomize = 104, widthOfReset = 144;
    auto area = getLocalBounds().reduced(space);
    sliders.setBounds(area.removeFromTop(sliders.getHeight()));
    auto buttons = area.removeFromBottom(look::size::touchTarget);
    reset.setBounds(buttons.removeFromRight(widthOfReset));
    buttons.removeFromRight(space);
    randomize.setBounds(buttons.removeFromRight(widthOfRandomize));
}

} // namespace iconsequence
