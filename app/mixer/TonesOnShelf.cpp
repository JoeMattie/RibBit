#include "TonesOnShelf.h"
#include "pedals/ConsoleFuzz.h"

namespace iconsequence::mixer {

TonesOnShelf::TonesOnShelf(AppContext& context, const EffectShelf& shelfToUse,
                           const juce::OwnedArray<EffectCard>& cardsToUse)
    : app(context), shelf(shelfToUse), cards(cardsToUse)
{
    for (int number = 0; number < effectPlaceCount; ++number) {
        auto& pedal = *pedals.emplace_back(std::make_unique<Pedal>(context, number));
        pedal.tones.onNewDevice = [this, &pedal] {
            if (const auto place = pedal.tones.place())
                rest(pedal, *cards[*place]);
        };
    }
}

void TonesOnShelf::update(LiveEngine::Clock::time_point now, bool isLessMovement, bool isPlaying)
{
    const auto rack = shelf.rack();
    for (int number = 0; number < static_cast<int>(pedals.size()); ++number) {
        const int place = firstPlaceOf(rack) + number;
        auto* card = number < placesIn(rack) ? cards[place] : nullptr;
        const bool canSurf = card && card->showsSurf() && isPlaying && !isLessMovement && shelf.isShowing();
        const bool isSeen = card && (canSurf || card->showsTones() || card->showsSpectrum()) && shelf.isInView(*card);
        auto& pedal = *pedals[static_cast<size_t>(number)];
        // Replacing a spectrum with a wave in the same place must also drop the old samples.
        if (isSeen && pedal.surf.has_value() != canSurf)
            watch(pedal, std::nullopt);
        watch(pedal, isSeen ? std::optional{place} : std::nullopt);
        if (isSeen && canSurf)
            surf(pedal, *card, app.engine.watchedSoundOnPedal(number), now);
        else if (isSeen)
            show(pedal, now, isLessMovement);
    }
}

void TonesOnShelf::surf(Pedal& pedal, EffectCard& card, const WatchedSound& sound, LiveEngine::Clock::time_point now)
{
    if (!pedal.surf)
        pedal.surf.emplace();
    auto& ride = *pedal.surf;
    const auto frames = sound.framesHeard();
    if (std::exchange(ride.framesSeen, frames) != frames)
        ride.waves.add(waveOf(sound, pedal.tones.sampleRate()), now, app.heard.delaySeconds());

    while (const auto wave = ride.waves.next(now)) {
        if ((*wave)[frogColumn] != 0) {
            ride.wave = *wave;
            pedal.lastHeard = now;
        }
    }
    // Keep the last crest through short gaps. The backlight stays steady.
    if (!pedal.lastHeard || now - *pedal.lastHeard >= std::chrono::milliseconds{150})
        ride.wave = {};
    card.showSurf(ride.wave);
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
    pedal.surf.reset();
    card.showSurf({});
}

} // namespace iconsequence::mixer
