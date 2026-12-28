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
