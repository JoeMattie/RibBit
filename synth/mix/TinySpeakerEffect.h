#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/TracksInLanes.h"

#include <cstdint>

namespace iconsequence {

class TinySpeakerEffect {
    static constexpr auto count = speakerNames.size();

    struct Filter {
        float g, damping, scale;
        struct State {
            float band = 0, low = 0;
        };
        struct Output {
            float high, band, low;
        };
        Output run(State& state, float input) const;
    };

    struct Box {
        Filter bass, formant, treble;
        float gain, presence;
        struct State {
            Filter::State bass, formant, treble;
        };
        float run(State& state, float input) const;
    };

    struct Channel {
        std::array<Box::State, count> filters{};
        float envelope = 0, load = 0, gate = 1, noiseGain = 0;
        float previous = 0, root = 1;
        int remaining = 0;
        std::uint32_t frame = 0;
    };

    struct Rates {
        explicit Rates(double rate);
        float sampleRate, attack, release, sag, fade;
        int tail;
    };

    struct Knobs {
        std::array<Box, count> boxes{};
        std::array<float, count> weights{};
        float drive, starve, noise, gain;
    };

    struct Row {
        static constexpr std::size_t mostFrames = 16;
        using Rates = TinySpeakerEffect::Rates;
        using Knobs = TinySpeakerEffect::Knobs;
        struct Stretch {
            std::array<Lanes, mostFrames> sounds{}, amounts{};
            Lanes* loudest = nullptr;
        };
        std::array<Channel, laneCount> channels{};
        void letThrough(Stretch& stretch, std::span<const Knobs> knobs, const Rates& rates);
        bool isSilent(const Rates&) const;
    };

public:
    TinySpeakerEffect(double sampleRate, float levelOfZero) : way(sampleRate, levelOfZero) { way.leave(); }
    void follow(const HeardTinySpeaker& wanted, const TracksInLanes<Row>::Amounts& amounts);
    void arrive();
    void leave() { way.leave(); }
    void letThrough(const TrackBlocks& tracks, float* loudest = nullptr);
    void turnDown(const std::array<float, trackCount>& gains) { way.turnDown(gains); }
    bool isAnyUsed() const { return way.isAnyUsed(); }
    bool isSilent() const { return way.isSilent(); }

private:
    Knobs next();
    static float amplifier(Channel& channel, float input, const Knobs& knobs, const Rates& rates, float time);
    static float process(Channel& channel, float input, const Knobs& knobs, const Rates& rates);
    TracksInLanes<Row> way;
    SmoothGain size, dirt, battery, noise, volume;
    std::array<SmoothGain, count> weights;
    std::array<Box, count> boxes{};
    float lastSize = -1;
};

} // namespace iconsequence
