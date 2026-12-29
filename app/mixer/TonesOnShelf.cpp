#include "TonesOnShelf.h"

namespace iconsequence::mixer {

TonesOnShelf::TonesOnShelf(AppContext& context, const EffectShelf& shelfToUse,
                           const juce::OwnedArray<EffectCard>& cardsToUse)
    : shelf(shelfToUse), cards(cardsToUse)
{
    for (int number = 0; number < effectPlaceCount; ++number) {
        auto& pedal = *pedals.emplace_back(std::make_unique<Pedal>(context, number));
        pedal.tones.onNewDevice = [this, &pedal] {
            if (const auto place = pedal.tones.place())
                rest(pedal, *cards[*place]);
        };
    }
}

void TonesOnShelf::update(LiveEngine::Clock::time_point now, bool isLessMovement)
{
    const auto rack = shelf.rack();
    for (int number = 0; number < static_cast<int>(pedals.size()); ++number) {
        const int place = firstPlaceOf(rack) + number;
        const bool isSeen = number < placesIn(rack) && (cards[place]->showsTones() || cards[place]->showsSpectrum()) &&
                            shelf.isInView(*cards[place]);
        auto& pedal = *pedals[static_cast<size_t>(number)];
        watch(pedal, isSeen ? std::optional{place} : std::nullopt);
        if (isSeen)
            show(pedal, now, isLessMovement);
    }
}

void TonesOnShelf::rest()
{
    for (const auto& pedal : pedals)
        watch(*pedal, std::nullopt);
}

void TonesOnShelf::watch(Pedal& pedal, std::optional<int> place)
{
    const auto before = pedal.tones.place();
    if (place == before)
        return;
    pedal.tones.close();
    if (before)
        rest(pedal, *cards[*before]); // It must not stand there with an old sound.
    if (place)
        pedal.tones.open(*place);
}

void TonesOnShelf::show(Pedal& pedal, LiveEngine::Clock::time_point now, bool isLessMovement)
{
    constexpr auto shortPause = std::chrono::seconds{1}; // The screen of an EQ would flash in each one.
    pedal.tones.update();
    auto& card = *cards[*pedal.tones.place()];
    if (card.showsSpectrum()) {
        pedal.bars.update(pedal.tones.justHeard(), now, isLessMovement);
        return card.showBars(pedal.bars.picture());
    }
    const auto& levels = pedal.tones.levels();
    const auto loudest = *std::max_element(levels.begin(), levels.end());
    if (loudest > HeardTones::bottom)
        pedal.lastHeard = now;
    card.showTones(levels, pedal.lastHeard && now - *pedal.lastHeard < shortPause);
    if (card.hasFrog())
        card.openMouth(pedal.mouth.update(loudest, now) && !isLessMovement);
}

void TonesOnShelf::rest(Pedal& pedal, EffectCard& card)
{
    pedal.lastHeard.reset();
    pedal.mouth = {};
    pedal.bars = {};
    card.showTones(pedal.tones.levels(), false); // They are all silent now.
    card.openMouth(false);
    card.showBars({});
}

} // namespace iconsequence::mixer
