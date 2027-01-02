#pragma once

#include "synth/mix/HalfBand.h"
#include "synth/mix/HeardValue.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <span>
#include <type_traits>

namespace iconsequence {

/// The way of all tracks through an effect that gives each its own share. A Row takes the two sides of four tracks at
/// once, and says with its Knobs, Rates and Stretch what it works with, as Tubes does. Safe on the sound thread.
///
/// Some rows let out what goes through a few samples late. They have an `inside` in their Stretch. Then all of a track
/// waits as long as soon as anything of it goes through, or the two parts would take away some of its highs.
template <typename Row>
class TracksInLanes {
public:
    using Knobs = typename Row::Knobs;
    using Rates = typename Row::Rates;

    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<HeardValue, trackCount>;

    /// `levelOfZero` is what a person sees as 0 dB. For tracks, it is fullLevel.
    TracksInLanes(double sampleRate, float levelOfZero)
        : moveFrames(static_cast<int>(moveSeconds * sampleRate)), allRates(sampleRate)
    {
        full.fill(levelOfZero);
    }

    bool hasLeft() const { return !isIn; }
    const Rates& rates() const { return allRates; }

    /// So long everything takes that a person moves, or that a note changes without Glide.
    int framesOfMove() const { return moveFrames; }

    /// Counts for what comes next. It moves there without a click. The first time, it starts there at once.
    void follow(const Amounts& amounts)
    {
        moveTo(amounts);
        isIn = true;
    }

    /// All tracks go past it from now on, also without a click.
    void leave()
    {
        if (!isIn && !isNew)
            return; // They are on their way, or gone.
        moveTo({});
        isIn = false;
    }

    /// Is at once where it was going. That clicks while anything sounds in it.
    void arrive()
    {
        for (std::size_t track = 0; track < trackCount; ++track) {
            inside[track].arrive();
            amountOf[track].arrive();
        }
    }

    /// If not, nobody can hear what changes in it.
    bool isAnyUsed() const
    {
        for (std::size_t track = 0; track < trackCount; ++track)
            if (isUsed(track))
                return true;
        return false;
    }

    /// Changes the tracks where they are. One that does not go through needs no samples. `knobsOfNextFrame` is asked
    /// once for each frame, unless there is nothing to do. `loudest` rises to the loudest sample that comes out of a
    /// row, without what goes past it. Only a row with a `loudest` in its Stretch says that.
    template <typename KnobsOfNextFrame, typename Screen = std::nullptr_t>
    void letThrough(const TrackBlocks& tracks, KnobsOfNextFrame knobsOfNextFrame, float* loudest = nullptr,
        Screen screen = nullptr)
    {
        if (!isAnyUsed() && isSilent())
            return; // It stays so for the whole block. Most places hold another effect, or none.
        const int frames = tracks.front().frames();
        for (int done = 0; done < frames; done += mostAtOnce) {
            Stretch stretch;
            stretch.frames = static_cast<std::size_t>(std::min(mostAtOnce, frames - done));
            stretch.loudest = loudest;
            for (std::size_t track = 0; track < trackCount; ++track)
                if (isUsed(track))
                    stretch.tracks[track] = tracks[track].part(done, static_cast<int>(stretch.frames));
            if (!setOut(stretch) && isSilent())
                continue;
            for (std::size_t frame = 0; frame < stretch.frames; ++frame)
                stretch.knobs[frame] = knobsOfNextFrame();
            for (std::size_t row = 0; row < rowCount; ++row)
                letThrough(row, stretch);
            if constexpr (!std::is_same_v<Screen, std::nullptr_t>)
                if (screen.isWatched())
                    show(stretch, screen);
        }
    }

    /// Each track is this much quieter from now on, and it treats them as before.
    void turnDown(const std::array<float, trackCount>& gains)
    {
        std::ranges::transform(full, gains, full.begin(), std::multiplies{});
    }

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const
    {
        return std::ranges::all_of(rows, [this](const Row& row) { return row.isSilent(allRates); });
    }

private:
    static constexpr double moveSeconds = 0.02; // As for a fader.
    static constexpr int mostAtOnce = static_cast<int>(Row::mostFrames);
    static constexpr std::size_t tracksInRow = laneCount / 2;
    static constexpr std::size_t rowCount = trackCount / tracksInRow;
    static constexpr bool comesLate = requires(typename Row::Stretch lanes) { lanes.inside; };
    static constexpr bool saysHowLoud = requires(typename Row::Stretch lanes) { lanes.loudest; };

    /// How a track goes through, for each frame of a short stretch.
    struct Way {
        bool isUsed = false;
        std::array<float, Row::mostFrames> inside;
        std::array<float, Row::mostFrames> amount;
    };

    /// A short stretch of the tracks.
    struct Stretch {
        TrackBlocks tracks;
        std::size_t frames;
        std::array<Way, trackCount> ways;
        std::array<Knobs, Row::mostFrames> knobs;
        float* loudest; ///< Null when nobody wants to know.
    };

    template <typename Screen>
    static void show(const Stretch& stretch, Screen screen)
    {
        std::array<float, Row::mostFrames> left{}, right{};
        for (std::size_t track = 0; track < trackCount; ++track) {
            const Way& way = stretch.ways[track];
            if (!way.isUsed)
                continue;
            const auto& sound = stretch.tracks[track];
            for (std::size_t frame = 0; frame < stretch.frames; ++frame) {
                left[frame] += sound.left[frame] * way.amount[frame];
                right[frame] += sound.right[frame] * way.amount[frame];
            }
        }
        screen.add(std::span(left).first(stretch.frames), std::span(right).first(stretch.frames));
    }

    bool isUsed(std::size_t track) const
    {
        const SmoothGain& way = comesLate ? inside[track] : amountOf[track];
        return !way.isStill() || way.now() != 0;
    }

    void moveTo(const Amounts& amounts)
    {
        for (std::size_t track = 0; track < trackCount; ++track) {
            // It is 0 for something that is not a number.
            const float amount = std::min(std::max(0.0f, amounts[track].now), 1.0f);
            const float isInside = amount != 0 ? 1.0f : 0.0f;
            if (isNew) {
                amountOf[track].jumpTo(amount);
                inside[track].jumpTo(isInside);
            } else {
                amountOf[track].follow({amount, amounts[track].slides && isIn}, moveFrames);
                inside[track].moveTo(isInside, moveFrames);
            }
        }
        isNew = false;
    }

    /// Begins and ends slowly. The filters take a few samples until a sound that comes in out of nothing is there, and
    /// a straight way would let some of that be heard.
    static float softly(float way) { return way * way * (3 - 2 * way); }

    /// Works out the ways of the next frames, and says whether any track is used.
    bool setOut(Stretch& stretch)
    {
        bool isAny = false;
        for (std::size_t track = 0; track < trackCount; ++track) {
            Way& way = stretch.ways[track];
            way.isUsed = isUsed(track);
            isAny = isAny || way.isUsed;
            for (std::size_t frame = 0; way.isUsed && frame < stretch.frames; ++frame) {
                way.inside[frame] = softly(inside[track].next());
                way.amount[frame] = amountOf[track].next();
            }
        }
        return isAny;
    }

    static bool hasSound(const StereoBlock& track)
    {
        const auto isSound = [](float sample) { return sample != 0; };
        return std::ranges::any_of(track.left, isSound) || std::ranges::any_of(track.right, isSound);
    }

    void letThrough(std::size_t row, const Stretch& stretch)
    {
        const std::size_t firstTrack = row * tracksInRow;
        bool isNeeded = !rows[row].isSilent(allRates);
        for (std::size_t track = firstTrack; track < firstTrack + tracksInRow; ++track)
            isNeeded = isNeeded || (stretch.ways[track].isUsed && hasSound(stretch.tracks[track]));
        if (!isNeeded) {
            if constexpr (requires(Row& r) { r.skipSilence(stretch.frames, allRates); })
                rows[row].skipSilence(stretch.frames, allRates);
            return;
        }

        typename Row::Stretch lanes;
        for (std::size_t n = 0; n < tracksInRow; ++n) {
            const Way& way = stretch.ways[firstTrack + n];
            const StereoBlock& track = stretch.tracks[firstTrack + n];
            const float level = full[firstTrack + n];
            const float toFull = level > 0 ? 1 / level : 0.0f;
            for (std::size_t frame = 0; way.isUsed && frame < stretch.frames; ++frame) {
                lanes.sounds[frame][2 * n] = toFull * track.left[frame];
                lanes.sounds[frame][2 * n + 1] = toFull * track.right[frame];
                if constexpr (comesLate)
                    lanes.inside[frame][2 * n] = lanes.inside[frame][2 * n + 1] = way.inside[frame];
                lanes.amounts[frame][2 * n] = lanes.amounts[frame][2 * n + 1] = way.amount[frame];
            }
        }
        [[maybe_unused]] Lanes loudest{};
        if constexpr (saysHowLoud)
            lanes.loudest = stretch.loudest != nullptr ? &loudest : nullptr;
        if constexpr (requires(Row& r, std::size_t index) { r.setRow(index); })
            rows[row].setRow(row);
        rows[row].letThrough(lanes, std::span(stretch.knobs).first(stretch.frames), allRates);
        for (std::size_t n = 0; n < tracksInRow; ++n) {
            if constexpr (saysHowLoud)
                if (stretch.loudest != nullptr)
                    *stretch.loudest = std::max(
                        *stretch.loudest, full[firstTrack + n] * std::max(loudest[2 * n], loudest[2 * n + 1]));
            const Way& way = stretch.ways[firstTrack + n];
            const StereoBlock& track = stretch.tracks[firstTrack + n];
            for (std::size_t frame = 0; way.isUsed && frame < stretch.frames; ++frame) {
                if ((comesLate ? way.inside[frame] : way.amount[frame]) == 0)
                    continue; // Its samples stay as they are.
                track.left[frame] = full[firstTrack + n] * lanes.sounds[frame][2 * n];
                track.right[frame] = full[firstTrack + n] * lanes.sounds[frame][2 * n + 1];
            }
        }
    }

    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< If not, an amount comes all the way from 0, also while it slides.
    std::array<float, trackCount> full; ///< The level of each track that counts as 0 dB. Lower after turnDown().

    /// 1 as soon as anything of a track goes through.
    std::array<SmoothGain, trackCount> inside;
    std::array<SmoothGain, trackCount> amountOf;
    Rates allRates;
    std::array<Row, rowCount> rows;
};

} // namespace iconsequence
