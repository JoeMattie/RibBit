#pragma once

#include "synth/mix/EqBandFilter.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedPlaces.h"
#include "synth/mix/WatchedSound.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// The sound of an Eq. Each track goes through it by itself, and what goes through is no longer heard without it. With
/// all bands at 0 dB it gives back the exact samples. Safe on the sound thread.
class EqEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<HeardValue, trackCount>;

    explicit EqEffect(double sampleRateToUse);
    EqEffect(double sampleRateToUse, float levelOfZero);

    /// Counts for what comes next. It moves there without a click. A new EqEffect starts there at once. Nobody looks at
    /// `isOn` here: for an EQ that is off, call leave().
    void follow(const HeardEq& eq, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();
    /// Whether it has left, or never came. What still goes through it is on its way out.
    bool hasLeft() const { return !isIn; }

    /// Is at once where it was going. That clicks while anything sounds in it.
    void arrive();

    /// Changes the tracks where they are. `screen` gets what comes out, and changes nothing of it.
    /// `shown` gets how far each band reacted in this block when given.
    void letThrough(const TrackBlocks& tracks, SoundToScreen screen = {}, EqReaction* shown = nullptr);

    /// Its steps of a few frames begin anew with the next frame. A song that starts here sounds the same each time.
    void beginSteps();

    /// Turns down what still rings in it, because each track is this much quieter from now on.
    void turnDown(const std::array<float, trackCount>& gains);
    void turnDown(const std::array<float, trackCount>& gains, float overallGain);

    /// Forgets what the detectors have heard, because the song starts anew.
    void startAfresh();

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const;
    /// The same, and every Threshold has let go.
    bool isAtRest() const;

private:
    using Lanes = EqBandFilter::Lanes;

    void moveTo(const Amounts& amounts);
    void beginStep();
    template <typename Frame>
    void letThrough(
        const TrackBlocks& tracks, std::size_t start, std::size_t frames, SoundToScreen screen, EqReaction* shown);
    bool isInUse() const;
    std::size_t laneCount() const;
    bool wouldChangeNothing(const TrackBlocks& tracks, std::size_t start, std::size_t frames) const;

    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    std::array<EqBandFilter, Eq::bandCount> bands;
    EqSoloFilter solo;
    std::array<SmoothGain, trackCount> amountOf;
    /// Whether any of a track goes through in this step. It counts for the whole step, or the sound would depend on the
    /// size of the blocks.
    std::array<bool, trackCount> isUsed{};
    Lanes loudestIn{}; ///< Of what went in since this step began.
    std::size_t frameInStep = 0;
};

} // namespace iconsequence
