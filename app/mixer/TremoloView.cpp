#include "TremoloView.h"
#include "PlaceOfEffect.h"

#include <algorithm>

namespace iconsequence::mixer {

TremoloView::TremoloView(AppContext& contextToUse) : context(contextToUse)
{
    editor.beforeEdit = [this] {
        if (beforePress)
            beforePress();
    };
    editor.onLength = [this](TremoloPatternLength length) {
        if (!canEditPattern())
            return;
        if (const auto* current = tremoloInSong(); current != nullptr && current->patternLength != length) {
            auto updated = *current;
            updated.patternLength = length;
            applyChange(updated);
        }
    };
    editor.onQuickFill = [this](const TremoloStepLevels& levels) {
        if (!canEditPattern())
            return;
        if (const auto* current = tremoloInSong(); current != nullptr && current->stepLevels != levels) {
            auto updated = *current;
            updated.stepLevels = levels;
            applyChange(updated);
        }
    };
    editor.onSetStep = [this](int step, int level) {
        if (!canEditPattern())
            return;
        if (const auto* current = tremoloInSong(); current != nullptr) {
            const auto index = static_cast<size_t>(std::clamp(step, 0, static_cast<int>(tremoloStepCount) - 1));
            const TremoloStepLevel wanted{level};
            if (current->stepLevels[index] == wanted)
                return;
            auto updated = *current;
            updated.stepLevels[index] = wanted;
            applyChange(updated, context.workspace.isHeld(&editor) ? &editor : nullptr);
        }
    };
    editor.onBeginPaint = [this] {
        if (canEditPattern())
            context.workspace.hold(&editor);
    };
    editor.onPaintSteps = [this](const TremoloStepLevels& levels) {
        if (!context.workspace.isHeld(&editor))
            return;
        if (const auto* current = tremoloInSong(); current != nullptr && current->stepLevels != levels) {
            auto updated = *current;
            updated.stepLevels = levels;
            applyChange(updated, &editor);
        }
    };
    editor.onEndPaint = [this] { context.workspace.letGoOfSlider(&editor); };
    editor.onCancelPaint = [this] { context.workspace.takeBackSlider(&editor); };
    editor.onClose = [this] {
        if (onClose)
            onClose();
    };
}

TremoloView::~TremoloView()
{
    context.workspace.letGoOfSlider(&editor);
}

void TremoloView::open(int place)
{
    openPlace = place;
    editor.setPlaceName(nameOfPlace(place));
}

void TremoloView::close()
{
    forgetInput();
    openPlace.reset();
    editor.showPlayheadStep(std::nullopt);
}

void TremoloView::show(const Effect& effect)
{
    editor.show(std::get<Tremolo>(effect));
}

void TremoloView::forgetInput()
{
    editor.forgetInput();
    context.workspace.letGoOfSlider(&editor);
}

const Tremolo* TremoloView::tremoloInSong() const
{
    if (!openPlace)
        return nullptr;
    return std::get_if<Tremolo>(&effectAt(context.editor.song(), *openPlace));
}

bool TremoloView::canEditPattern() const
{
    return openPlace.has_value() && !context.workspace.isGridHeld() && !context.workspace.refusesWhileArmed();
}

void TremoloView::applyChange(const Tremolo& updated, HeldSlider slider)
{
    if (openPlace)
        context.workspace.change(setEffectAt(*openPlace, updated), slider);
}

} // namespace iconsequence::mixer
