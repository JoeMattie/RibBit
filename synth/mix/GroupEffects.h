#pragma once

#include "core/model/Song.h"
#include "synth/mix/EffectChain.h"
#include "synth/mix/ExtraDelay.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/SidechainLevels.h"
#include "synth/mix/StereoBlock.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/voices/Leftovers.h"

#include <array>
#include <cstddef>
#include <deque>
#include <optional>
#include <vector>

namespace iconsequence {

/// The effects of each four tracks together. In a song with any of them, each group goes through its effects as one
/// sound, and joins the mix after its volume. Without any, the tracks go into the mix one by one, as if this were not
/// there. So such a song sounds the same as before, sample by sample.
///
/// A Maximizer makes its group late. Then everything else waits, so that all comes together. Safe on the sound thread,
/// apart from the constructor and makeRoomFor().
class GroupEffects {
public:
    using Gains = std::array<float, rowCount>;

    /// No block may be longer than `mostFrames`.
    GroupEffects(double sampleRate, int mostFrames);

    /// See EffectChain::makeRoomFor().
    void makeRoomFor(const Song& song);

    /// How many samples late the mix comes out with these effects. The group with the most Maximizers counts.
    int delayFrames(const HeardGroups& wanted) const;
    static int mostDelayFrames(double sampleRate) { return EffectChain::mostDelayFrames(sampleRate, Rack::group1); }

    /// First in each block. `tracks` are as they come out of the effects of the rack, and stay like that. `place` and
    /// `sidechains` are as in EffectRack::filter().
    void letThrough(const TrackBlocks& tracks,
        const HeardGroups& wanted,
        double stepFrames,
        const std::optional<PlaceInPattern>& place,
        const EffectsOnScreen& onScreen = {},
        const SidechainLevels& sidechains = {});

    /// Whether the groups have gone through their effects in this block. If so, no track goes into the mix by itself.
    bool isInUse() const { return isUsed; }
    /// What has come out of the effects of this group, for its volume.
    StereoBlock soundOf(std::size_t group) { return roomFor(group, blockFrames); }

    /// `mix` has what comes back from the effects of the rack, and all tracks when this is not in use. The groups join
    /// it here.
    void addTo(StereoBlock mix);

    /// The same for what still sounds of the song before, with the effects of that song. `earlier` has the volumes in
    /// it already. Afterwards its first block is the sum of all, and nothing of use is left in the others.
    void addUpSongBefore(const TrackBlocks& earlier);

    /// Ends all echoes with a short fade, as EffectChain::end(). `last` is how the mix ends that has gone in so far,
    /// and it becomes the end of what comes out. `volumes` are those of the groups now.
    bool end(StereoBlock last, bool isAnything, const Gains& volumes);

    /// The same, because another song is opened. See EffectChain::leaveSong(). `gain` is that of everything after the
    /// groups.
    bool leaveSong(StereoBlock last, bool isAnything, const Gains& volumes, float gain);

    /// See EffectChain::startAfresh(). It is for the tracks as they come in here.
    void startAfresh(bool ringsBefore);

    /// See EffectRack::goesBySteps().
    bool goesBySteps() const;

    /// Whether the effects of this group still ring into its volume.
    bool isRinging(std::size_t group) const { return groups[group].effects.isRinging(); }
    /// Whether anything can still come into the mix without new sound.
    bool isRinging() const;
    bool isSilent() const;
    /// The same, and what comes next is mixed as after a long silence.
    bool isAtRest() const;

private:
    /// A sound that waits for a group that is late.
    struct Waiting {
        Waiting(double sampleRate, int longestEnd);

        /// See EffectChain::beginAgain().
        void beginAgain(bool isInMidSound);
        void letThrough(StereoBlock sound);
        /// An end has to wait together with the sound that it belongs to. False when nothing waits.
        bool takeEnd(StereoBlock last);
        /// Another song is opened. What waits here goes to `before`, as much quieter as `gain` says.
        void leaveSong(Waiting& before, float gain);
        bool hasMore() const { return delay.hasMore() || !ends.isEmpty(); }
        bool isAtRest() const { return delay.isSilent() && ends.isEmpty(); }
        bool isInUse() const { return delay.isInUse() || !ends.isEmpty(); }

        ExtraDelay delay;
        Leftovers ends;
        float gainOfEnds = 1;
    };

    struct Group {
        Group(double sampleRate, int mostFrames, int longestEnd, Rack rack);

        EffectChain effects;
        Waiting waiting;
        Waiting waitingOfSongBefore;
    };

    void beginUse();
    StereoBlock roomFor(std::size_t group, int frames);
    template <typename EndOfGroup>
    bool addEnds(StereoBlock last, bool isAnything, const Gains& volumes, EndOfGroup endOfGroup);

    bool isUsed = false;
    bool isWanted = false; ///< Whether the last block had any effect.
    bool isUsedBySongBefore = false;
    int blockFrames = 0;      ///< Of the last block.
    std::deque<Group> groups; ///< Always rowCount.
    std::vector<float> sums;  ///< Room for each group, first its left side and then the right one.
    std::vector<float> ending;
    Waiting others; ///< What goes into the mix without going through a group.
    Waiting othersOfSongBefore;
};

} // namespace iconsequence
