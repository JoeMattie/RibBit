#pragma once

#include "synth/mix/StereoBlock.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace iconsequence {

/// Silent sentinel for short-term LUFS readouts (below the -70 LUFS gate; displayed as "--").
inline constexpr float lufsSilent = -100.0f;
inline constexpr double lufsAbsoluteGate = -70.0;
inline constexpr double lufsRelativeGateOffset = -10.0;

/// Sample-rate-accurate ITU-R BS.1770-4 K-weighting stereo filter (Stage 1 pre-filter shelf + Stage 2 RLB high-pass).
/// Safe on the sound thread: zero heap allocations, no locks.
class KWeightingFilter {
public:
    explicit KWeightingFilter(double sampleRate);

    /// Filters one stereo frame and returns the summed K-weighted squared energy (yL^2 + yR^2).
    double processFrame(float left, float right) noexcept;

    /// Resets filter memory to zero.
    void reset() noexcept;

    /// Flushes sub-threshold filter states to zero to avoid denormals.
    void flushTiny() noexcept;

    bool isSilent() const noexcept;

private:
    struct Biquad {
        double b0 = 1;
        double b1 = 0;
        double b2 = 0;
        double a1 = 0;
        double a2 = 0;
    };

    struct State {
        double z1 = 0;
        double z2 = 0;
    };

    static double tick(const Biquad& c, State& s, double x) noexcept;

    Biquad stage1;
    Biquad stage2;
    State left1;
    State left2;
    State right1;
    State right2;
};

/// ITU-R BS.1770-4 / EBU R128 3.0-second short-term K-weighted loudness meter (30 x 100 ms hops).
/// Safe on the sound thread: fixed storage, zero heap allocations.
class ShortTermLufs {
public:
    static constexpr std::size_t hopCount = 30; ///< 30 x 100 ms = 3.0 seconds.

    explicit ShortTermLufs(double sampleRate);

    /// Feeds stereo samples into the 3-second sliding window.
    void add(StereoBlock sound) noexcept;

    /// Latest short-term loudness in LUFS, or lufsSilent when below -70 LUFS.
    float lufs() const noexcept { return latest; }

    /// True when the meter holds no energy and its filter states are zero.
    bool isSilent() const noexcept { return silent; }

    /// Resets all window history and filter states.
    void reset() noexcept;

private:
    void finishHop() noexcept;

    KWeightingFilter filter;
    int hopFrames = 1;
    std::array<double, hopCount> hops{};
    std::size_t nextHop = 0;
    double currentEnergy = 0;
    int currentFrames = 0;
    float latest = lufsSilent;
    bool silent = true;
};

/// Whole-song loudness summary produced during export.
struct ExportLoudness {
    /// BS.1770-4 gated integrated loudness in LUFS. Empty if shorter than 400 ms or below -70 LUFS.
    std::optional<double> integratedLufs{};
    /// Sample peak in dBFS. Empty if completely silent.
    std::optional<double> samplePeakDbfs{};

    friend bool operator==(const ExportLoudness&, const ExportLoudness&) = default;
};

/// Single-pass streaming ITU-R BS.1770-4 gated integrated LUFS (-70 LUFS abs + -10 LU rel) and sample peak meter.
/// For export threads (accumulates one double per 100 ms hop).
class IntegratedLufs {
public:
    static constexpr std::size_t hopsPerBlock = 4; ///< 4 x 100 ms = 400 ms block, 75% overlap.

    explicit IntegratedLufs(double sampleRate);

    /// Feeds stereo samples into the single-pass accumulator.
    void add(StereoBlock sound);

    /// Computes gated integrated LUFS and sample peak dBFS, shifted by `gainDecibels` (e.g. -decibelsTurnedDown()).
    ExportLoudness finish(double gainDecibels = 0.0) const;

    void reset();

private:
    KWeightingFilter filter;
    int hopFrames = 1;
    std::vector<double> hopEnergies;
    double currentEnergy = 0;
    int currentFrames = 0;
    float samplePeak = 0;
};

} // namespace iconsequence
