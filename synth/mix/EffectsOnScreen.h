#pragma once

#include "synth/mix/StutterEffect.h"
#include "synth/mix/WatchedCompressor.h"
#include "synth/mix/WatchedPlaces.h"
#include "synth/mix/WatchedRounds.h"
#include "synth/mix/WatchedSends.h"
#include "synth/mix/WatchedSound.h"

namespace iconsequence {

/// One producer on the sound thread and one reader on the screen thread.
class WatchedStutters {
    static_assert(std::atomic<std::size_t>::is_always_lock_free && std::atomic<bool>::is_always_lock_free);
    // Each thread owns one picture. Exchange through the third so a slow reader never holds up playback.
    struct Place {
        std::atomic<bool> visible{false};
        std::array<std::optional<StutterPicture>, 3> pictures{};
        std::size_t writing = 0, reading = 1;
        static constexpr std::size_t fresh = 4;
        std::atomic<std::size_t> middle{2};
    };

public:
    void stop()
    {
        for (std::size_t i = 0; i < slots.size(); ++i)
            look(i, false);
    }

    void show(std::size_t place, StutterEffect* effect)
    {
        auto& slot = slots[place];
        if (!slot.visible.load(std::memory_order_relaxed))
            return;
        slot.pictures[slot.writing] = effect != nullptr ? effect->picture() : std::nullopt;
        slot.writing = slot.middle.exchange(slot.writing | Place::fresh, std::memory_order_acq_rel) & ~Place::fresh;
    }

    std::optional<StutterPicture> look(std::size_t place, bool visible)
    {
        auto& slot = slots[place];
        const bool wasVisible = slot.visible.load(std::memory_order_relaxed);
        if (!visible && !wasVisible)
            return std::nullopt;
        slot.visible.store(visible, std::memory_order_relaxed);
        if ((slot.middle.load(std::memory_order_relaxed) & Place::fresh) != 0)
            slot.reading = slot.middle.exchange(slot.reading, std::memory_order_acq_rel) & ~Place::fresh;
        if (!visible || !wasVisible)
            slot.pictures[slot.reading].reset();
        return slot.pictures[slot.reading];
    }

private:
    std::vector<Place> slots = std::vector<Place>(allEffectPlaceCount);
};

/// What the pictures of effects want to know. Null for each that nobody looks at.
struct EffectsOnScreen {
    WatchedSounds* sounds = nullptr;
    WatchedPlaces* compressors = nullptr;
    WatchedCompressor* compressor = nullptr;
    WatchedPlaces* reverbs = nullptr; ///< And amps.
    WatchedPlaces* gates = nullptr;
    WatchedPlaces* loudnessIn = nullptr;
    WatchedPlaces* cutoffs = nullptr;
    WatchedPlaces* flangerSweeps = nullptr;
    WatchedDelays* delays = nullptr;
    WatchedSends* sends = nullptr;
    WatchedStutters* stutters = nullptr;
    WatchedRounds* rounds = nullptr; ///< Also while nobody looks, see roundToShow().
    WatchedEqs* eqs = nullptr;
    WatchedLufs* lufs = nullptr;
    WatchedBumperHits* bumperHits = nullptr;
    WatchedTremoloSteps* tremoloSteps = nullptr;
};

} // namespace iconsequence
