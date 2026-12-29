#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/DucksByNotes.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/Sidechains.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedPlaces.h"
#include "synth/mix/WatchedRounds.h"

#include <array>
#include <optional>

namespace iconsequence {

/// How far the sound is back at this share of a round, from 0 to 1. A way down or back takes at least `shortest`,
/// which is a share of the round too.
double opennessInRound(const PumperDuck& duck, double share, double shortest);

/// The gain at this share of a round, for a picture of all of it.
float gainInRound(const Pumper& pumper, double share, double shortest);

/// The sound of a Pumper. It ducks all that goes through by the place in the song alone and never listens to it, so
/// each place sounds the same whenever it is played. When the song goes backwards, so does the duck: the sound is all
/// the way down when the step of the beat begins, and then comes back as fast as it goes down forwards.
///
/// With a Sidechain, it goes by the notes of that track instead, as they are heard, also while the song stands still.
///
/// Where it does nothing, it gives back the exact samples. It holds no sound, and nothing comes later than before. Safe
/// on the sound thread.
class PumperEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<HeardValue, trackCount>;

    explicit PumperEffect(double sampleRateToUse);

    /// Counts for what comes next. It moves there without a click. A new PumperEffect starts there at once.
    /// `stepFramesNow` is the length of a step now, also while the song is stopped.
    void follow(const HeardPumper& pumper, const Amounts& amounts, double stepFramesNow);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Changes the tracks where they are. `place` is that of the first frame, and no step may begin after that. It is
    /// empty while the song stands still. Then the sound comes back and stays whole, unless there is a Sidechain.
    ///
    /// `shown` is for the screen. It gets the duck also while no track goes through, because the song alone makes it.
    /// After leave(), it stays as it is. `shownRound` gets how loud the tracks come in, in the same way. With a
    /// Sidechain, the round is that of the duck that goes on, and it stands still between two ducks. It also gets each
    /// note of that track.
    void letThrough(const TrackBlocks& tracks,
        const std::optional<PlaceInPattern>& place,
        Squash* shown = nullptr,
        WatchedRound* shownRound = nullptr,
        const Sidechains& sidechains = {});

    /// Is at once where it was going, also with the amounts. That clicks while anything goes through a track.
    void arrive();

    /// Forgets the notes that it has listened to, so that the next one starts the same duck each time. That can click.
    void startAfresh() { ducks.startAfresh(); }

    /// Whether anything of a track goes through. After leave(), that goes on for a moment.
    bool hasTracks() const;

    /// Whether the sound is whole, so that whatever comes next is not still on its way back.
    bool isAtRest() const { return gain == 1 && ducks.isAtRest(); }

private:
    void set(const HeardPumper& wanted);
    void moveTo(const Amounts& amounts);
    void letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, int start, int frames);
    float next(const std::optional<PlaceInPattern>& place, int frame);
    float gainUnheard(const std::optional<PlaceInPattern>& place, int frame) const;
    double openness(const PlaceInPattern& place, int frame, const PumperDuck& duck) const;
    double openness(const PlaceInPattern& place, const RoundsInSong::Moment& moment, const PumperDuck& duck) const;
    float loudestOf(const TrackBlocks& tracks, int start, int frames) const;
    void showRound(
        WatchedRound& shown, const std::optional<PlaceInPattern>& place, int start, int frames, float loudest);
    bool hasSidechain() const { return settings.sidechain.value() > 0; }
    double roundFrames() const;
    void passUnheard(int frames);

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    HeardPumper settings = asHeard(Pumper{});
    std::array<SmoothGain, trackCount> amountOf;

    RoundsInSong rounds; ///< Each begins on its beat, whatever the shift is.
    DucksByNotes ducks;  ///< Instead, with a Sidechain.
    double openUnheard = 1; ///< By the notes, while no track goes through.
    double stepFrames = 1;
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
