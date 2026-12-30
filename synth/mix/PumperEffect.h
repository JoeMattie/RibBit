#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/BassSplit.h"
#include "synth/mix/DucksByNotes.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/Sidechains.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedPlaces.h"
#include "synth/mix/WatchedRounds.h"
#include "synth/mix/WatchedSound.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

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
/// With Bass only, just the bass ducks, and the rest of the sound stays as loud as it is. Then all of a track goes
/// through a BassSplit as soon as anything of it goes through the pumper. That turns its phase, also between two ducks.
///
/// Nothing comes later than before. Without Bass only, it holds no sound and gives back the exact samples where it does
/// nothing. Safe on the sound thread.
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
    /// Whether it has left, or never came. What still goes through it is on its way out.
    bool hasLeft() const { return !isIn; }

    /// Changes the tracks where they are. `place` is that of the first frame, and no step may begin after that. It is
    /// empty while the song stands still. Then the sound comes back and stays whole, unless there is a Sidechain.
    ///
    /// `shown` is for the screen. It gets the duck also while no track goes through, because the song alone makes it.
    /// After leave(), it stays as it is. `shownRound` gets how loud the tracks come in, in the same way. With a
    /// Sidechain, the round is that of the duck that goes on, and it stands still between two ducks. It also gets each
    /// note of that track. `screen` gets what comes out, all tracks together and each by its amount, and nothing while
    /// no track goes through.
    void letThrough(const TrackBlocks& tracks,
        const std::optional<PlaceInPattern>& place,
        Squash* shown = nullptr,
        WatchedRound* shownRound = nullptr,
        const Sidechains& sidechains = {},
        SoundToScreen screen = {});

    /// Is at once where it was going, also with the amounts. That clicks while anything goes through a track.
    void arrive();

    /// Forgets the notes that it has listened to, so that the next one starts the same duck each time. That can click.
    void startAfresh() { ducks.startAfresh(); }

    /// Whether anything of a track goes through. After leave(), that goes on for a moment.
    bool hasTracks() const;

    /// What still rings in it is this much quieter from now on.
    void turnDown(const std::array<float, trackCount>& gains);

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const { return !isRinging; }

    /// Whether the sound is whole, so that whatever comes next is not still on its way back.
    bool isAtRest() const { return gain == 1 && ducks.isAtRest(); }

private:
    static constexpr int mostAtOnce = 32;
    static constexpr std::size_t tracksInRow = laneCount / 2; ///< They go through a BassSplit side by side.

    /// How the tracks go through their split, for each frame of a short stretch.
    struct SplitWay {
        std::span<const float> changes; ///< Of the bass, by the duck.
        std::array<BassSplit::Point, mostAtOnce> points;
        std::array<float, mostAtOnce> shares; ///< Of the split, in what is heard.
    };

    /// What comes out in a short stretch, all tracks together, for a picture.
    struct ComingOut {
        bool isWatched; ///< Or it stays empty.
        std::array<float, mostAtOnce> left{};
        std::array<float, mostAtOnce> right{};
    };

    void set(const HeardPumper& wanted);
    void moveTo(const Amounts& amounts);
    void letThrough(const TrackBlocks& tracks,
        const std::optional<PlaceInPattern>& place,
        int start,
        int frames,
        SoundToScreen screen);
    void letThroughWhole(const TrackBlocks& tracks, int start, std::span<const float> changes, ComingOut& out);
    void letThroughSplit(const TrackBlocks& tracks, int start, std::span<const float> changes, ComingOut& out);
    void letRowThrough(std::size_t row, const TrackBlocks& tracks, int start, const SplitWay& way, ComingOut& out);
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
    bool isUsed(std::size_t track) const;
    bool isSplitUsed() const { return !split.isStill() || split.now() != 0; }
    void followBass(HeardValue hertz);

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    HeardPumper settings = asHeard(Pumper{});
    std::array<SmoothGain, trackCount> amountOf;
    std::array<SmoothGain, trackCount> insideOf; ///< 1 as soon as anything of a track goes through, for the split.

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
    std::optional<PumperCurve> previousCurve{};
    SmoothGain curveBlend; ///< Crossfades smoothly over 20 ms when customCurve changes live.

    SmoothGain split;        ///< 1 with Bass only.
    SmoothGain splitOctaves; ///< Its frequency, as in BassSplit::Point::at().
    std::array<BassSplit, trackCount / tracksInRow> splitOfRow;
    bool isRinging = false; ///< Whether any of them holds something.

    float gain = 1;
    bool jumps = true; ///< Nobody hears it now, so the next frame has its gain at once.
    float loudnessShown = 0; ///< Of what comes in, for a picture.
};

} // namespace iconsequence
