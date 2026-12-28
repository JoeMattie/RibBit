#include "CompressorView.h"

namespace iconsequence::mixer {

namespace {
const EffectSetting& thresholdSetting()
{
    return kindOf(Compressor{})->rows.front().settings.front();
}
} // namespace

CompressorView::CompressorView(AppContext& contextToUse) : context(contextToUse), sound(history, thresholdSetting()) {}

CompressorView::~CompressorView()
{
    context.engine.watchedCompressor().watch(std::nullopt); // The panel can close while the view is open.
}

std::vector<BoxOfSetting> CompressorView::settingsInPicture()
{
    return {{sound.threshold(), *kindOf(Compressor{}), thresholdSetting()}};
}

void CompressorView::open(int place)
{
    context.engine.watchedCompressor().watch(place);
}

void CompressorView::close()
{
    context.engine.watchedCompressor().watch(std::nullopt);
    forgetInput();
    history.clear();
}

void CompressorView::moveWithSound()
{
    const auto now = SquashHistory::Clock::now();
    if (history.update(context.engine.watchedCompressor().takeNew(), now, context.heard.delaySeconds()))
        sound.soundMoved();
}

void CompressorView::show(const Effect& effect)
{
    sound.show(std::get<Compressor>(effect));
}

void CompressorView::forgetInput()
{
    sound.threshold().endDrag();
}

} // namespace iconsequence::mixer
