#include "EqView.h"
#include "EqSettings.h"

namespace iconsequence::mixer {

// What the point of a band stands for.
static LargeView::Settings settingsOf(int band)
{
    LargeView::Settings all;
    for (const auto& row : eqBandSettings()[static_cast<size_t>(band)].amounts.rows)
        for (const auto& setting : row.settings)
            all.push_back(setting.id);
    return all;
}

EqView::EqView(AppContext& contextToUse) : context(contextToUse)
{
    bands.onTouch = [this](int band) { choose(band); };
    bands.onPress = [this](const EffectButton& button) { onPress(button); };
    bands.beforePress = [this] { beforePress(); };
    curve.onTouch = [this](int band) { choose(band); };
    curve.onGrab = [this](int band) { onGrab(settingsOf(band)); };
    curve.onMove = [this](int band, const Eq& eq) { onMove(settingsOf(band), eq); };
    curve.onTakeBack = [this] { onTakeBack(); };
    curve.onLetGo = [this] { onLetGo(); };
    curve.onRightClick = [this](int band) { onTakeOutOfNote(settingsOf(band)); };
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

// A point has the edge when the note changes anything of its band.
void EqView::showWhatIsInNote()
{
    EqCurve::Bands inNote{};
    for (int band = 0; band < Eq::bandCount; ++band)
        inNote[static_cast<size_t>(band)] = bands.isInNote(band);
    curve.showInNote(inNote);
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
