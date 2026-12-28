#include "EqView.h"

namespace iconsequence::mixer {

EqView::EqView(AppContext& contextToUse) : context(contextToUse)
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
    context.sound.addChangeListener(this);
    useSampleRate();
}

EqView::~EqView()
{
    context.sound.removeChangeListener(this);
    context.engine.watchedEq().watch(std::nullopt); // The panel can close while the view is open.
}

void EqView::open(int place)
{
    context.engine.watchedEq().watch(place);
}

void EqView::close()
{
    context.engine.watchedEq().watch(std::nullopt);
    forgetInput();
    clearSpectrum();
}

void EqView::clearSpectrum()
{
    spectrum = {};
    curve.showSpectrum(spectrum.levels());
}

void EqView::moveWithSound()
{
    const auto now = EqSpectrum::Clock::now();
    if (spectrum.update(context.engine.watchedEq(), sampleRate, now, context.heard.delaySeconds()))
        curve.showSpectrum(spectrum.levels());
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

// The sound device has begun anew, maybe with another sample rate. What came before does not fit to that.
void EqView::changeListenerCallback(juce::ChangeBroadcaster*)
{
    useSampleRate();
    auto& watched = context.engine.watchedEq();
    watched.watch(watched.place());
    clearSpectrum();
}

void EqView::useSampleRate()
{
    if (const auto rate = context.sound.status().sampleRate; rate > 0)
        sampleRate = rate;
    curve.setSampleRate(sampleRate);
}

} // namespace iconsequence::mixer
