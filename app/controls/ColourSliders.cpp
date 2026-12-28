#include "ColourSliders.h"

namespace iconsequence {

// With a name and a number.
class ColourSliders::Slider final : public EscapableSlider {
public:
    Slider(const juce::String& name, const juce::String& explanation, int highestValue, const juce::String& unit)
        : EscapableSlider(LinearHorizontal, NoTextBox), highest(highestValue)
    {
        setTitle(name);
        setTooltip(explanation);
        setRange(0, highest, 1);
        setTextValueSuffix(unit);
        setWantsKeyboardFocus(true); // Tab goes to it. JUCE's own sliders take no keys.
        setMouseClickGrabsKeyboardFocus(false);
        setRepaintsOnMouseActivity(true);
        constexpr bool controlKeyChangesSpeed = false;
        setVelocityModeParameters(1.0, 1, 0.0, controlKeyChangesSpeed);
    }

    std::function<void()> onGrab, onLetGo;

    float share() const { return static_cast<float>(getValue() / highest); }

    // The colours are in equal steps along the bar.
    void show(float share, const std::vector<juce::Colour>& coloursAlongTheBar)
    {
        setValue(share * static_cast<float>(highest), juce::dontSendNotification);
        colours = coloursAlongTheBar;
        repaint();
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (isPressFromOther(event))
            return;
        onGrab();
        EscapableSlider::mouseDown(event);
    }
    void mouseUp(const juce::MouseEvent& event) override
    {
        if (isFromOther(event))
            return;
        mouseDrag(event); // The last movement can arrive with the release alone.
        EscapableSlider::mouseUp(event);
        onLetGo();
    }
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
    {
        if (!wheel.isInertial) // Or else it would go on after the fingers have left the trackpad.
            EscapableSlider::mouseWheelMove(event, wheel);
    }
    void enablementChanged() override { setAlpha(isEnabled() ? 1.0f : 0.5f); }

    void paint(juce::Graphics& g) override
    {
        const auto hasFocus = hasKeyboardFocus(false);
        const auto thickness = hasFocus ? look::size::focusRing : look::size::outline;
        const auto box = getLocalBounds().toFloat().reduced(thickness / 2);
        const auto isHovered = isEnabled() && isMouseOverOrDragging();
        g.setColour(look::colour::control.interpolatedWith(look::colour::text, isHovered ? 0.1f : 0.0f));
        g.fillRoundedRectangle(box, look::size::corner);
        if (hasFocus) {
            g.setColour(look::colour::focus);
            g.drawRoundedRectangle(box, look::size::corner, thickness);
        }

        const auto left = getPositionOfValue(0), right = getPositionOfValue(highest);
        auto area = getLocalBounds().toFloat().withLeft(left).withRight(right).reduced(0, 6.0f);
        const auto words = area.removeFromTop(15.0f);
        g.setFont(look::font::label());
        g.setColour(look::colour::textQuiet);
        g.drawText(getTitle(), words, juce::Justification::centredLeft);
        g.setColour(look::colour::text);
        g.drawText(getTextFromValue(getValue()), words, juce::Justification::centredRight);

        const auto bar = area.withTrimmedTop(3.0f);
        juce::ColourGradient gradient;
        gradient.point1 = bar.getTopLeft();
        gradient.point2 = bar.getTopRight();
        for (size_t index = 0; index < colours.size(); ++index)
            gradient.addColour(static_cast<double>(index) / static_cast<double>(colours.size() - 1), colours[index]);
        g.setGradientFill(gradient);
        g.fillRoundedRectangle(bar, 3.0f);
        drawMarker(g, bar);
    }

private:
    // White between two dark lines, so it shows on any colour.
    void drawMarker(juce::Graphics& g, juce::Rectangle<float> bar) const
    {
        const auto place = bar.withX(getPositionOfValue(getValue())).withWidth(0);
        g.setColour(look::colour::page);
        g.fillRoundedRectangle(place.expanded(4.5f, 3.0f), 3.0f);
        g.setColour(look::colour::text);
        g.fillRoundedRectangle(place.expanded(2.5f, 1.5f), 2.0f);
    }

    const int highest;
    std::vector<juce::Colour> colours;
};

ColourMix ColourMix::of(juce::Colour colour, const ColourMix& before)
{
    ColourMix mix;
    colour.getHSB(mix.hue, mix.saturation, mix.brightness);
    if (mix.brightness == 0.0f)
        mix.saturation = before.saturation;
    if (mix.saturation == 0.0f || mix.brightness == 0.0f)
        mix.hue = before.hue;
    return mix;
}

ColourSliders::ColourSliders()
    : hue(std::make_unique<Slider>("Hue", "Goes from red through yellow, green, blue and purple back to red", 360,
                                   juce::String::charToString(0xb0))),
      saturation(std::make_unique<Slider>("Saturation", "From grey to the full colour", 100, "%")),
      brightness(std::make_unique<Slider>("Brightness", "From black to the full colour", 100, "%"))
{
    add(*hue, &ColourMix::hue);
    add(*saturation, &ColourMix::saturation);
    add(*brightness, &ColourMix::brightness);
    setSize(widthOfAll, sliderHeight);
}

ColourSliders::~ColourSliders() = default;

void ColourSliders::add(Slider& slider, float ColourMix::* part)
{
    slider.onGrab = [this] { onGrab(); };
    slider.onLetGo = [this] { onLetGo(); };
    slider.onValueChange = [this, &slider, part] {
        auto wanted = mix;
        wanted.*part = slider.share();
        onMove(wanted, slider.isMouseButtonDown());
    };
    slider.onTakeBack = [this](double) { onTakeBack(); };
    addAndMakeVisible(slider);
}

void ColourSliders::show(const ColourMix& now)
{
    mix = now;
    std::vector<juce::Colour> allHues;
    for (int sixth = 0; sixth <= 6; ++sixth)
        allHues.push_back(juce::Colour::fromHSV(static_cast<float>(sixth) / 6.0f, 1.0f, 1.0f, 1.0f));
    hue->show(mix.hue, allHues);
    saturation->show(mix.saturation, {ColourMix{mix.hue, 0.0f, mix.brightness}.colour(),
                                      ColourMix{mix.hue, 1.0f, mix.brightness}.colour()});
    brightness->show(mix.brightness, {juce::Colours::black, ColourMix{mix.hue, mix.saturation, 1.0f}.colour()});
}

void ColourSliders::endDrag()
{
    for (auto* slider : {hue.get(), saturation.get(), brightness.get()})
        slider->endDrag();
}

void ColourSliders::resized()
{
    auto area = getLocalBounds();
    for (auto* slider : {hue.get(), saturation.get(), brightness.get()}) {
        slider->setBounds(area.removeFromLeft(sliderWidth));
        area.removeFromLeft(look::size::gap);
    }
}

} // namespace iconsequence
