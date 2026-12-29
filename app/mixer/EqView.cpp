#include "EqView.h"
#include "EqSettings.h"

namespace iconsequence::mixer {

// What the point of a band stands for.
static LargeView::Settings settingsOf(int band)
{
    const auto& ofBand = eqBandSettings()[static_cast<size_t>(band)];
    LargeView::Settings all;
    for (const auto& row : ofBand.types.rows)
        all.push_back(row.buttons.front().id); // The others are choices of the same setting.
    for (const auto& row : ofBand.amounts.rows)
        for (const auto& setting : row.settings)
            all.push_back(setting.id);
    return all;
}

EqView::EqView(AppContext& context) : tones(context)
{
    bands.onTouch = [this](int band) { choose(band); };
    curve.onTouch = [this](int band) { choose(band); };
    curve.onGrab = [this](int band) { onGrab(settingsOf(band)); };
    curve.onMove = [this](int band, const Eq& eq) { onMove(settingsOf(band), eq); };
    curve.onTakeBack = [this] { onTakeBack(); };
    curve.onLetGo = [this] { onLetGo(); };
    curve.onRightClick = [this](int band) { onTakeOutOfNote(settingsOf(band)); };
    curve.beforeMove = [this] { beforePress(); };
    choose(0);
    curve.setSampleRate(tones.sampleRate());
    tones.onNewDevice = [this] {
        curve.setSampleRate(tones.sampleRate());
        curve.showTones(tones.levels());
    };
}

void EqView::open(int place)
{
    tones.open(place);
}

void EqView::close()
{
    tones.close();
    forgetInput();
    curve.showTones(tones.levels());
}

void EqView::moveWithSound()
{
    if (tones.update())
        curve.showTones(tones.levels());
}

void EqView::show(const Effect& effect)
{
    bands.show(effect);
    curve.show(std::get<Eq>(effect)); // Last, because it can end a drag, which shows both again.
}

// A point has the edge when the note changes anything of its band.
void EqView::showWhatIsInNote()
{
    EqCurve::Bands inNote{};
    for (int band = 0; band < Eq::bandCount; ++band)
        inNote[static_cast<size_t>(band)] = std::ranges::any_of(settingsOf(band), isInNote);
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

} // namespace iconsequence::mixer
