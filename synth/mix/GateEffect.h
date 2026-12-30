#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/Sidechains.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedPlaces.h"

#include <array>

namespace iconsequence {

/// The sound of a Gate. It has a door for each track, which goes by the louder side of that track alone. With a
/// Sidechain, all doors go by that track, so they move as one.
///
/// A track whose door is open keeps its exact samples, and one whose door is shut is quieter by the Range, or silent
/// when that is Full. It holds no sound, and nothing comes later than before. Safe on the sound thread.
class GateEffect {
public:
    /// The share of each track that goes through, from 0 to 1. It says how much is cut, and not when.
    using Amounts = std::array<HeardValue, trackCount>;

    explicit GateEffect(double sampleRateToUse);
    GateEffect(double sampleRateToUse, float levelOfZero);

    /// Counts for what comes next. It moves there without a click. A new GateEffect starts there at once, with all
    /// doors shut. The door of a track that comes in later is open at first, so that a sound that is there already does
    /// not dip. With a Sidechain, it stands as those of the other tracks.
    void follow(const HeardGate& gate, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Changes the tracks where they are. `shown` gets how far it is open, if there is one. `sidechains` are for these
    /// frames.
    void letThrough(const TrackBlocks& tracks, Opening* shown = nullptr, const Sidechains& sidechains = {});

    /// Each track is this much quieter from now on, and the doors open and shut as before.
    void turnDown(const std::array<float, trackCount>& gains);

    /// If not, nobody can hear what changes in it.
    bool isAnyUsed() const;

    /// Shuts all doors, and has its Threshold and Range at once, as a new one does. The amounts still take their way.
    /// Only for a moment when nothing sounds in it, or it would click.
    void startAfresh();

    /// Is at once where it was going, also with the amounts. That clicks while anything goes through a track.
    void arrive();

    /// Whether the next sound finds the doors as in a new one. Those of tracks that do not go through do not count.
    bool isAtRest() const;

private:
    struct Door {
        float way = 0;       ///< How far it is open, from 0 to 1.
        bool opens = false;  ///< Also while it stands open.
        int quietFrames = 0; ///< In a row, up to now. Only counts while it opens.
    };

    static constexpr int mostAtOnce = 32;
    using Frames = std::array<float, mostAtOnce>;

    /// The same for all tracks in these frames.
    struct Line {
        /// What a track has to be louder than, or its door does not open. As a share of its 0 dB.
        Frames thresholds{};
        Frames cuts{};   ///< The share of a track that a shut door takes away.
        Frames levels{}; ///< How loud the track of the Sidechain is. 1 is its 0 dB.
    };

    void moveTo(const Amounts& amounts);
    void set(const HeardGate& wanted);
    bool hasSidechain() const { return settings.sidechain.value() > 0; }
    Door doorOfNewcomer() const;
    void letThrough(StereoBlock track, std::size_t number, const Line& line);
    Line nextLine(int count);
    void move(Door& door, float level, float line) const;
    float opening() const;

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    HeardGate settings = asHeard(Gate{});
    std::array<SmoothGain, trackCount> amountOf;
    std::array<Door, trackCount> doors;

    SmoothGain threshold;  ///< In decibels.
    SmoothGain cut;        ///< The share of the sound that a shut door takes away.
    float attackStep = 0;  ///< The share of the way that one frame takes.
    float releaseStep = 0; ///< The same for the way back.
    int holdFrames = 0;

    /// The level of each track that counts as 0 dB. Lower after turnDown().
    std::array<float, trackCount> zeroDecibels;
};

} // namespace iconsequence
