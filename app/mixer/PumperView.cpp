#include "PumperView.h"

#include "core/edit/SongCommands.h"

namespace iconsequence::mixer {

PumperView::PumperView(AppContext& contextToUse) : context(contextToUse)
{
    sound.beforeEdit = [this] { beforePress(); };
    sound.onEditCurve = [this](std::optional<PumperCurve> curve, bool isDrag) { editCurve(curve, isDrag); };
    sound.onEndDrag = [this] { context.workspace.letGoOfSlider(&sound); };
    sound.onClose = [this] { onClose(); };
}

void PumperView::open(int place)
{
    openPlace = place;
    sound.setPlace(place);
}

void PumperView::close()
{
    forgetInput();
    openPlace = -1;
    sound.showRound({});
}

void PumperView::show(const Effect& effect)
{
    sound.show(std::get<Pumper>(effect));
}

void PumperView::showRound(const HeardRound::Picture& picture)
{
    sound.showRound(picture);
}

void PumperView::forgetInput()
{
    sound.forgetInput();
}

void PumperView::editCurve(std::optional<PumperCurve> curve, bool isDrag)
{
    if (openPlace < 0)
        return;
    if (context.workspace.isGridHeld() || context.workspace.refusesWhileArmed()) {
        sound.forgetInput();
        return;
    }
    context.workspace.change(setPumperCurve(openPlace, curve), isDrag ? &sound : nullptr);
}

} // namespace iconsequence::mixer
