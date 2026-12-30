#include "EqView.h"

namespace iconsequence::mixer {

EqView::EqView(AppContext& context) : tones(context)
{
    connect(curve, *this);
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
    curve.showReaction({});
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
    curve.showInNote(bandsInNote(*this));
}

void EqView::forgetInput()
{
    curve.forgetInput();
}

} // namespace iconsequence::mixer
