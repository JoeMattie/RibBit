#include "EqView.h"

namespace iconsequence::mixer {

EqView::EqView(AppContext& context) : sound(context.sound)
{
    bands.onTouch = [this](int band) { choose(band); };
    bands.onChange = [this](SliderBox& box, const Effect& effect) {
        show(effect); // Another part of the view can move before the next show(), and must not take this back.
        onChange(box, effect);
    };
    bands.onPress = [this](const Effect& effect) { onPress(effect); };
    bands.beforePress = [this] { beforePress(); };
    curve.onTouch = [this](int band) { choose(band); };
    curve.onChange = [this](const Eq& eq) {
        show(eq);
        onChange(curve, eq);
    };
    curve.onGrab = [this] { onGrab(); };
    curve.onLetGo = [this] { onLetGo(); };
    curve.beforeMove = [this] { beforePress(); };
    choose(0);
    sound.addChangeListener(this);
    useSampleRate();
}

EqView::~EqView()
{
    sound.removeChangeListener(this);
}

void EqView::show(const Effect& effect)
{
    curve.show(std::get<Eq>(effect));
    bands.show(effect);
}

void EqView::forgetInput()
{
    curve.forgetInput();
    bands.forgetInput();
}

juce::String EqView::hint() const
{
    return "Drag a point to change Frequency and Gain. The wheel, or a drag with the right button, changes Q.";
}

void EqView::choose(int band)
{
    curve.choose(band);
    bands.choose(band);
}

void EqView::useSampleRate()
{
    if (const auto rate = sound.status().sampleRate; rate > 0)
        curve.setSampleRate(rate);
}

} // namespace iconsequence::mixer
