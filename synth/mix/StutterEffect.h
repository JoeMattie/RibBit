#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <memory>

namespace iconsequence {

struct StutterPicture {
    static constexpr int columns = 56;
    static constexpr double chopAt = 0.60;
    std::array<float, columns> peaks{};
    std::optional<float> head; ///< Share across the slice. Empty while only the glow remains.
    bool reverse = false;
    bool chop = false;

    friend bool operator==(const StutterPicture&, const StutterPicture&) = default;
};

class StutterEffect {
public:
    using Amounts = std::array<HeardValue, trackCount>;

    StutterEffect(double sampleRate, std::size_t place, std::size_t tracksToUse);
    void follow(const HeardStutter& wanted, const Amounts& amounts, double stepFrames);
    std::optional<StutterPicture> picture();
    void leave() { enabled = false; }
    void clear();
    void end();
    bool isSilent() const;
    void letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place);

private:
    struct Frame {
        float left;
        float right;
    };
    struct Lane {
        SmoothGain mix;
        SmoothGain fade;
        int head = 0;
        int recorded = 0;
        int captured = 0;
        int saved = 0;
        int length = 0; ///< A nonzero length freezes the last slice in the ring.
        double phase = 0;
        int elapsed = 0;
        Frame last{};
        Frame from{};
        int remaining = 0;
        bool reverse = false;
        SmoothGain gate;
        SmoothGain moving;

        std::optional<StutterPicture> slice;
        float peak = 0;

        void crossfade(int frames);
    };

    bool wantsSlice(const PlaceInPattern& place);
    void process(Lane& lane, Frame* ring, StereoBlock sound, bool repeat, int untilEnd);
    Frame capturedFrame(const Lane& lane, const Frame* ring, int offset) const;
    Frame read(Lane& lane, const Frame* ring);

    std::size_t slot;
    std::size_t tracksHere;
    int capacity;
    int fadeFrames;
    std::unique_ptr<Frame[]> samples;
    std::array<Lane, trackCount> lanes{};
    HeardStutter settings;
    bool enabled = false;
    int sliceFrames = 0;
    int burstFrames = 0;
    int period = 0;
    int steps = 0;
    double speed = 1;
    std::int64_t window = -1;
    bool chosen = false;
};

} // namespace iconsequence
