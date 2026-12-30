#include "FilterView.h"

namespace iconsequence::mixer {

// What the point stands for.
static const LargeView::Settings& settingsOfPoint()
{
    static const LargeView::Settings settings{"cutoff", "resonance"};
    return settings;
}

FilterView::FilterView(AppContext& context) : tones(context)
{
    curve.onGrab = [this] { onGrab(settingsOfPoint()); };
    curve.onMove = [this](const TrackFilter& filter) { onMove(settingsOfPoint(), filter); };
    curve.onTakeBack = [this] { onTakeBack(); };
    curve.onLetGo = [this] { onLetGo(); };
    curve.onRightClick = [this] { onTakeOutOfNote(settingsOfPoint()); };
    curve.beforeMove = [this] { beforePress(); };
    curve.setSampleRate(tones.sampleRate());
    tones.onNewDevice = [this] {
        curve.setSampleRate(tones.sampleRate());
        curve.showTones(tones.levels());
    };
}

void FilterView::open(int place)
{
    tones.open(place);
}

void FilterView::close()
{
    tones.close();
    forgetInput();
    curve.showTones(tones.levels());
    curve.showCutoff({});
}

void FilterView::moveWithSound()
{
    if (tones.update())
        curve.showTones(tones.levels());
}

void FilterView::show(const Effect& effect)
{
    curve.show(std::get<TrackFilter>(effect));
}

void FilterView::showWhatIsInNote()
{
    curve.showInNote(std::ranges::any_of(settingsOfPoint(), isInNote));
}

void FilterView::forgetInput()
{
    curve.forgetInput();
}

} // namespace iconsequence::mixer
