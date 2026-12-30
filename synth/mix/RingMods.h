#pragma once

#include "synth/mix/HalfBand.h"
#include "synth/mix/LaneRests.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// Analytic carrier sample pair: real carrier `c` and exact 90-degree quadrature partner `s`.
struct CarrierPair {
    float c = 0;
    float s = 0;
};

/// Sample-rate-dependent constants for the ring modulator: equiripple 7+7 TPT 1st-order all-pass Hilbert
/// phase-splitter coefficients and DC-blocker coefficient, plus band-limited mipmapped carrier lookup.
struct RingModRates {
    static constexpr std::size_t hilbertSections = 7;

    explicit RingModRates(double sampleRateToUse);

    /// Evaluates the band-limited analytic carrier pair at normalized phase in [0, 1), wave morph share in [0, 1]
    /// (0 = Sine, 1/3 = Triangle, 2/3 = Saw, 1 = Square), and normalized frequency `phaseInc = carrierHz / sampleRate`.
    CarrierPair sampleCarrier(double phase, float waveShare, double phaseInc) const;

    double sampleRate = 48000.0;
    double maxHarmonicCycle = 0.375; ///< Upper harmonic ceiling in cycles per sample, <= min(0.42, 18000 / sampleRate).
    int framesOfRest = 2400;
    int framesOfTailRest = 2400;
    float dcStep = 0; ///< 1-pole high-pass step for wet-path DC blocking (~10 Hz).
    /// TPT 1st-order all-pass coefficients g = p / (1 + p) for the two quadrature branches.
    std::array<float, hilbertSections> hilbertA{};
    std::array<float, hilbertSections> hilbertB{};
};

/// 4-track (8-lane SIMD) stateful Hilbert phase-splitter and wet-path DC blocker for RingModEffect.
class RingModRow {
public:
    /// Determines which lanes are awake for one frame and prepares sanitized input in `heard`.
    Lanes beginFrame(const Lanes& sound, const Lanes& amount, Lanes& heard, const RingModRates& rates);

    /// Processes one awake frame of four stereo tracks (8 lanes). `amount` is the effective wet share (track send * mix)
    /// per lane; `carrierC` and `carrierS` are per-lane analytic carrier samples; `wBoth`, `wUp`, `wDown` are the
    /// smoothed direction weights (summing to 1).
    void processAwakeFrame(Lanes& sound,
        const Lanes& heard,
        const Lanes& amount,
        const Lanes& awake,
        const Lanes& carrierC,
        const Lanes& carrierS,
        float wBoth,
        float wUp,
        float wDown,
        const RingModRates& rates);

    void turnDown(std::span<const float, laneCount / 2> gains);
    void reset();
    void forget(std::size_t lane);
    bool isSilent(const RingModRates& rates) const { return rests.isAllAtRest(rates.framesOfRest, rates.framesOfTailRest); }

private:
    LaneRests rests;
    std::array<Lanes, RingModRates::hilbertSections> stateA{};
    std::array<Lanes, RingModRates::hilbertSections> stateB{};
    Lanes dcState{};
};

} // namespace iconsequence
