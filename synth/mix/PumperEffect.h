#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedPlaces.h"
#include "synth/mix/WatchedRounds.h"
#include "synth/mix/WatchedSound.h"

#include <array>
#include <optional>

namespace iconsequence {

/// The form of a duck, which can be on its way to other settings. All in shares of a round but the shape.
struct PumperDuck {
    double attack;
    double hold;
    double release;
    double shape;
    double shift;
};

/// How far the sound is back at this share of a round, from 0 to 1. A way down or back takes at least `shortest`,
/// which is a share of the round too.
double opennessInRound(const PumperDuck& duck, double share, double shortest);

/// The gain at this share of a round, for a picture of all of it.
float gainInRound(const Pumper& pumper, double share, double shortest);

/// The sound of a Pumper. It ducks all that goes through by the place in the song alone and never listens to it, so
/// each place sounds the same whenever it is played. When the song goes backwards, so does the duck: the sound is all
/// the way down when the step of the beat begins, and then comes back as fast as it goes down forwards.
///
/// Where it does nothing, it gives back the exact samples. It holds no sound, and nothing comes later than before. Safe
/// on the sound thread.
class PumperEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<HeardValue, trackCount>;

    explicit PumperEffect(double sampleRateToUse);

    /// Counts for what comes next. It moves there without a click. A new PumperEffect starts there at once.
    void follow(const HeardPumper& pumper, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();
    /// Whether it has left, or never came. What still goes through it is on its way out.
    bool hasLeft() const { return !isIn; }

    /// Changes the tracks where they are. `place` is that of the first frame, and no step may begin after that. It is
    /// empty while the song stands still. Then the sound comes back and stays whole.
    ///
    /// `shown` is for the screen. It gets the duck also while no track goes through, because the song alone makes it.
    /// After leave(), it stays as it is. `shownRound` gets how loud the tracks come in, in the same way. `screen` gets
    /// what comes out, all tracks together and each by its amount, and nothing while no track goes through.
    void letThrough(const TrackBlocks& tracks,
        const std::optional<PlaceInPattern>& place,
        Squash* shown = nullptr,
        WatchedRound* shownRound = nullptr,
        SoundToScreen screen = {});

    /// Is at once where it was going, also with the amounts. That clicks while anything goes through a track.
    void arrive();

    /// Whether anything of a track goes through. After leave(), that goes on for a moment.
    bool hasTracks() const;

    /// Whether the sound is whole, so that whatever comes next is not still on its way back.
    bool isAtRest() const { return gain == 1; }

private:
    void set(const HeardPumper& wanted);
    void moveTo(const Amounts& amounts);
    void letThrough(const TrackBlocks& tracks,
        const std::optional<PlaceInPattern>& place,
        int start,
        int frames,
        SoundToScreen screen);
    float next(const std::optional<PlaceInPattern>& place, int frame);
    float gainUnheard(const std::optional<PlaceInPattern>& place, int frame) const;
    double openness(const PlaceInPattern& place, int frame, const PumperDuck& duck) const;
    double openness(const PlaceInPattern& place, const RoundsInSong::Moment& moment, const PumperDuck& duck) const;
    float loudestOf(const TrackBlocks& tracks, int start, int frames) const;
    void showRound(
        WatchedRound& shown, const std::optional<PlaceInPattern>& place, int start, int frames, float loudest);

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    HeardPumper settings = asHeard(Pumper{});
    std::array<SmoothGain, trackCount> amountOf;

    RoundsInSong rounds; ///< Each begins on its beat, whatever the shift is.
    SmoothGain depth;    ///< From 0 to 1, as the others.
    SmoothGain attack;
    SmoothGain hold;
    SmoothGain release;
    SmoothGain shape;
    SmoothGain shift;

    float gain = 1;
    bool jumps = true; ///< Nobody hears it now, so the next frame has its gain at once.
    float loudnessShown = 0; ///< Of what comes in, for a picture.
};

} // namespace iconsequence
