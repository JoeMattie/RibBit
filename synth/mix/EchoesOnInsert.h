#pragma once

#include "core/model/Song.h"
#include "synth/mix/DelayEffect.h"
#include "synth/mix/EffectsOnScreen.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/ReverbEffect.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WhenNeeded.h"
#include "synth/voices/Leftovers.h"

#include <array>
#include <cstddef>
#include <span>
#include <vector>

namespace iconsequence {

/// The delays and reverbs of FX 1 to 8 that stand on Insert. The tracks go through them one by one, and each gets its
/// own echoes added. So whatever comes next on that track changes the echoes too, and so do the effects and the volume
/// of its group. That takes a whole delay or reverb for each track, so only those with an amount have one. Safe on the
/// sound thread, apart from the constructor and makeRoomFor().
class EchoesOnInsert {
public:
    using Amounts = std::array<HeardValue, trackCount>;

    /// No block may be longer than `mostFrames`.
    EchoesOnInsert(double sampleRateToUse, int mostFrames);

    /// Allocates the memory that this song needs and that is not there yet. See EffectChain::makeRoomFor().
    void makeRoomFor(const Song& song);

    // For each place in each block: first follow(), after a new start arriveInSilence(), and then letThrough().

    /// `wanted` is NoEffect where nothing like that stands on Insert. A track without its memory gets no echoes. A new
    /// amount takes `moveFrames`, but `isFirstBlock` has everything at once. When `startsInSilence` is true, silent
    /// echoes clear their Duck before following `wanted`.
    void follow(std::size_t number,
        const HeardEffect& wanted,
        const Amounts& amounts,
        double stepFrames,
        int moveFrames,
        bool isFirstBlock,
        bool startsInSilence = false);
    /// As EffectRack::Passage::arriveInSilence().
    bool arriveInSilence(std::size_t number, bool isQuiet);
    /// Also tells the pictures of this place, if one of these stands there. `stepFrames` is the length of a step now.
    void letThrough(
        std::size_t number, const TrackBlocks& tracks, double stepFrames, const EffectsOnScreen& onScreen);
    /// `earlier` is as in EffectRack::filter().
    void addEndsOfSongBefore(std::size_t number, const TrackBlocks& earlier);

    /// Whether one of these stands in this place now.
    bool standIn(std::size_t number) const { return places[number].kind != Kind::none; }

    /// Ends all echoes with a short fade. That comes out with the next block, each on its own track.
    void end();
    /// The same, because another song is opened. Each track is this much quieter in addEndsOfSongBefore().
    void leaveSong(const std::array<float, trackCount>& gains);

    /// Whether anything can still come without new sound.
    bool isRinging() const;
    /// Not that either, and nothing is left of the song before.
    bool isSilent() const;
    /// The same, and every Duck has let go completely.
    bool isAtRest() const;

private:
    enum class Kind { none, delay, reverb };
    static Kind kindOf(const HeardEffect& effect);

    struct Track {
        bool hasRoomFor(Kind kind) const;
        bool hasEchoes() const { return !delay.isSilent() || !reverb.isSilent(); }
        bool needsPlayed() const { return delay.needsPlayed() || reverb.needsPlayed(); }
        bool isRinging() const { return hasEchoes() || !ends.isEmpty(); }
        bool isAtRest() const { return delay.isAtRest() && reverb.isAtRest(); }

        // No more than one of them sounds, because another kind of effect ends the one before.
        WhenNeeded<DelayEffect> delay;
        WhenNeeded<ReverbEffect> reverb;
        SmoothGain amount;
        Leftovers ends; ///< Of echoes that are over.
        Leftovers endsOfSongBefore;
    };

    struct Place {
        bool isClosed() const { return entrance.isStill() && entrance.now() == 0; }

        std::array<Track, trackCount> tracks;
        Kind kind = Kind::none;
        SmoothGain entrance;  ///< Of what goes into them. As in EffectRack.
        bool isInUse = false; ///< Otherwise nothing rings here either.
    };

    static bool goInto(
        Track& track, SmoothGain entrance, StereoBlock sound, StereoBlock in, std::span<float> playedHere);
    void end(Place& place);

    double sampleRate;
    int fadeFrames;
    std::vector<Place> places;   ///< Always effectPlaceCount.
    std::vector<float> incoming; ///< For one track, first the left side and then the right one.
    std::vector<float> played;   ///< How loud each frame of a track is, for its Duck.
    std::vector<float> together; ///< The same of all tracks, for a picture.
    std::vector<float> ending;
    std::vector<float> silence;
};

} // namespace iconsequence
