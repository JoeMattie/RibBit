#include "EqView.h"
#include "EqSettings.h"

namespace iconsequence::mixer {

// What the point of a band stands for. The type of a band that has no choice is nothing that anybody can set.
static LargeView::Settings settingsOf(int band)
{
    const auto& [type, frequency, gain, q] = eqBandSettings()[static_cast<size_t>(band)];
    LargeView::Settings all{frequency.id, gain.id, q.id};
    if (controlOf(Eq{}, type.id) != nullptr)
        all.push_back(type.id);
    return all;
}

EqView::EqView(AppContext& context) : tones(context)
{
    curve.onTouch = [this](int band) { onChooseBand(band); };
    curve.onGrab = [this](int band) { onGrab(settingsOf(band)); };
    curve.onMove = [this](int band, const Eq& eq) { onMove(settingsOf(band), eq); };
    curve.onTakeBack = [this] { onTakeBack(); };
    curve.onLetGo = [this] { onLetGo(); };
    curve.onRightClick = [this](int band) { onTakeOutOfNote(settingsOf(band)); };
    curve.beforeMove = [this] { beforePress(); };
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
    curve.show(std::get<Eq>(effect));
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
}

} // namespace iconsequence::mixer
