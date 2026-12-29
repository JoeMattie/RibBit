#include "DelayView.h"

#include "core/playback/Timing.h"

namespace iconsequence::mixer {

DelayView::DelayView(AppContext& contextToUse) : context(contextToUse)
{
    using Point = EchoPicture::Point;
    echoes.onGrab = [this](Point point) { onGrab(EchoPicture::settingsOf(point)); };
    echoes.onMove = [this](Point point, const Delay& delay) { onMove(EchoPicture::settingsOf(point), delay); };
    echoes.onTakeBack = [this] { onTakeBack(); };
    echoes.onLetGo = [this] { onLetGo(); };
    echoes.onRightClick = [this](Point point) { onTakeOutOfNote(EchoPicture::settingsOf(point)); };
    echoes.beforeMove = [this] { beforePress(); };
}

DelayView::~DelayView()
{
    context.engine.watchedSends().watch(std::nullopt); // The panel can close while the view is open.
}

void DelayView::open(int place)
{
    context.engine.watchedSends().watch(place);
}

void DelayView::close()
{
    context.engine.watchedSends().watch(std::nullopt);
    forgetInput();
    history.clear();
}

void DelayView::moveWithSound()
{
    const auto now = SentHistory::Clock::now();
    if (history.update(context.engine.watchedSends().takeNew(), now, context.heard.delaySeconds(), stepOfSong()))
        echoes.soundMoved();
}

double DelayView::stepOfSong() const
{
    constexpr double inSeconds = 1; // Instead of the frames of a sample rate.
    return framesPerStep(context.editor.song().tempo, inSeconds) * (context.workspace.isAtHalfSpeed() ? 2 : 1);
}

void DelayView::show(const Effect& effect)
{
    echoes.show(std::get<Delay>(effect));
}

void DelayView::showWhatIsInNote()
{
    echoes.showInNote([this](EchoPicture::Point point) {
        return std::ranges::any_of(EchoPicture::settingsOf(point), isInNote);
    });
}

void DelayView::forgetInput()
{
    echoes.forgetInput();
}

} // namespace iconsequence::mixer
