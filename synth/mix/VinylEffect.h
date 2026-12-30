#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <cstdint>
#include <vector>

namespace iconsequence {

class VinylEffect {
public:
    VinylEffect(double rate, float zeroDecibels, int channels);

    void follow(const HeardVinyl& vinyl, const std::array<HeardValue, trackCount>& amounts);
    void leave();
    void arrive();
    void startAfresh();
    void reset();
    void letThrough(const TrackBlocks& tracks);
    void turnDown(const std::array<float, trackCount>& gains);
    bool isAnyUsed() const;
    bool isSilent() const;
    bool isAtRest() const { return isSilent(); }

private:
    struct Stereo {
        float left = 0;
        float right = 0;
    };

    struct Groove {
        SmoothGain mix;
        Stereo bass, treble;
        float side = 0;
        float rumble = 0;
        float tick = 0;
        float level = 1;
        int tail = 0;
        int written = 0;
        int cursor = 0;
        std::vector<Stereo> history;

        Stereo read(double delay) const;
        void clear();
    };

    struct Frame {
        double warp;
        double lag;
        float live;
        float speed;
        float lowCut;
        float highCut;
        float width;
        float wear;
        float crackle;
        float noise;
    };

    Frame nextFrame();
    Stereo colour(Groove& groove, Stereo sample, const Frame& frame, std::uint32_t seed) const;
    Stereo play(Groove& groove, Stereo input, const Frame& frame, std::uint32_t seed) const;

    double sampleRate;
    float full;
    int moveFrames;
    int tailFrames;
    float sideRate;
    float rumbleRate;
    float tickDecay;
    std::vector<Groove> grooves;
    SmoothGain year, wear, crackle, warp, noise;
    bool isIn = false;
    bool stop = false;
    double speed = 1;
    double lag = 0;
    std::uint32_t position = 0;
};

} // namespace iconsequence
