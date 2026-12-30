#include "CompressorView.h"

namespace iconsequence::mixer {

CompressorView::CompressorView(AppContext& contextToUse) : context(contextToUse), sound(history) {}

CompressorView::~CompressorView()
{
    context.engine.watchedCompressor().watch(std::nullopt); // The panel can close while the view is open.
}

std::vector<BoxOfSetting> CompressorView::boxes()
{
    return sound.boxes();
}

std::vector<ButtonOfSetting> CompressorView::buttons()
{
    return sound.buttons();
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
    const auto& compressor = std::get<Compressor>(effect);
    if (std::exchange(listensTo, compressor.sidechain) != compressor.sidechain) {
        history.clear(); // What has run by so far was another sound.
        sound.soundMoved();
    }
    sound.show(compressor);
}

void CompressorView::forgetInput()
{
    for (const auto& each : sound.boxes())
        each.box.endDrag();
}

} // namespace iconsequence::mixer
