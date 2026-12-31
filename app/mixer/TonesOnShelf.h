#pragma once

#include "EffectCard.h"
#include "EffectShelf.h"
#include "FallingBars.h"
#include "FrogMouth.h"
#include "TonesOnScreen.h"

namespace iconsequence::mixer {

// The sound on the small screens of the pedals, and the frogs of EQ and Fuzz. Only those that are switched on and in view
// cost anything, and of the pumpers only those that show their spectrum.
class TonesOnShelf {
public:
    // The cards are as in AllEffects. They and the shelf have to outlive this.
    TonesOnShelf(AppContext&, const EffectShelf&, const juce::OwnedArray<EffectCard>&);

    // For each picture. With less movement, the frogs rest. The spectra still show what the effects do.
    void update(LiveEngine::Clock::time_point now, bool isLessMovement, bool isPlaying);
    void rest(); // Until the next update(). For when another song has come into view.

private:
    struct Surf {
        UntilHeard<SurfWave> waves;
        std::uint64_t framesSeen = 0;
        SurfWave wave{};
    };

    struct Pedal {
        Pedal(AppContext& context, int number) : tones(context, number) {}

        TonesOnScreen tones;
        std::optional<LiveEngine::Clock::time_point> lastHeard;
        FrogMouth mouth;
        FallingBars bars;
        std::optional<Surf> surf;
    };

    void surf(Pedal&, EffectCard&, const WatchedSound&, LiveEngine::Clock::time_point);
    void watch(Pedal&, std::optional<int> place);
    void show(Pedal&, LiveEngine::Clock::time_point now, bool isLessMovement);
    static void rest(Pedal&, EffectCard&);

    AppContext& app;
    const EffectShelf& shelf;
    const juce::OwnedArray<EffectCard>& cards;
    std::vector<std::unique_ptr<Pedal>> pedals; // As many as a rack can have.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TonesOnShelf)
};

} // namespace iconsequence::mixer
