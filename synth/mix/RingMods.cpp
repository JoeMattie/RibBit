#include "synth/mix/RingMods.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace iconsequence {

namespace {

constexpr std::size_t tableSize = 1024;
constexpr std::size_t mipCount = 13;
constexpr std::array<int, mipCount> mipHarmonics{64, 48, 32, 24, 16, 12, 8, 6, 5, 4, 3, 2, 1};
constexpr double dcCutoffHz = 10.0;
constexpr double hilbertMinHz = 20.0;
constexpr double hilbertMaxHz = 19500.0;
constexpr double hilbertMaxNormalized = 0.44;
constexpr double harmonicCeilingHz = 18000.0;
constexpr double harmonicCeilingNormalized = 0.42;

/// Complete elliptic integral of the first kind K(k) via Arithmetic-Geometric Mean.
double ellipticK(double k)
{
    double a = 1.0;
    double b = std::sqrt(std::max(0.0, 1.0 - k * k));
    for (int iter = 0; iter < 32 && std::abs(a - b) > 1e-15; ++iter) {
        const double nextA = 0.5 * (a + b);
        b = std::sqrt(a * b);
        a = nextA;
    }
    return std::numbers::pi / (2.0 * a);
}

/// Evaluate the elliptic functions sn and cn by descending from the arithmetic-geometric mean.
void ellipticSnCn(double u, double k, double& snOut, double& cnOut)
{
    std::array<double, 32> a{};
    std::array<double, 32> b{};
    std::array<double, 32> c{};
    a[0] = 1.0;
    b[0] = std::sqrt(std::max(0.0, 1.0 - k * k));
    c[0] = k;
    std::size_t count = 0;
    while (count + 1 < a.size() && std::abs(c[count]) > 1e-15) {
        const double aOld = a[count];
        const double bOld = b[count];
        ++count;
        a[count] = 0.5 * (aOld + bOld);
        b[count] = std::sqrt(aOld * bOld);
        c[count] = 0.5 * (aOld - bOld);
    }
    double phi = std::ldexp(a[count] * u, static_cast<int>(count));
    for (std::size_t idx = count; idx > 0; --idx) {
        const double ratio = std::clamp((c[idx] / a[idx]) * std::sin(phi), -1.0, 1.0);
        phi = 0.5 * (phi + std::asin(ratio));
    }
    snOut = std::sin(phi);
    cnOut = std::cos(phi);
}

/// Immutable band-limited analytic wavetables shared across all instances. Constructed once off the sound thread.
struct CarrierTables {
    using Table = std::array<float, tableSize + 1>;

    Table sineC{};
    Table sineS{};
    /// Indexed by [shapeIndex: 0=Tri, 1=Saw, 2=Square][mipLevel].
    std::array<std::array<Table, mipCount>, 3> waveC{};
    std::array<std::array<Table, mipCount>, 3> waveS{};

    CarrierTables()
    {
        for (std::size_t i = 0; i < tableSize; ++i) {
            const double angle = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(tableSize);
            sineC[i] = static_cast<float>(std::sin(angle));
            sineS[i] = static_cast<float>(-std::cos(angle));
        }
        sineC[tableSize] = sineC[0];
        sineS[tableSize] = sineS[0];

        constexpr double targetRms = 1.0 / std::numbers::sqrt2;
        for (std::size_t lvl = 0; lvl < mipCount; ++lvl) {
            const int maxH = mipHarmonics[lvl];
            if (maxH <= 1) {
                for (std::size_t s = 0; s < 3; ++s) {
                    waveC[s][lvl] = sineC;
                    waveS[s][lvl] = sineS;
                }
                continue;
            }
            std::array<std::array<double, tableSize>, 3> accC{};
            std::array<std::array<double, tableSize>, 3> accS{};
            for (int k = 1; k <= maxH; ++k) {
                const double x = std::numbers::pi * static_cast<double>(k) / static_cast<double>(maxH + 1);
                const double sigma = std::sin(x) / x;
                const double taper = sigma * sigma;
                const double invK = 1.0 / static_cast<double>(k);
                const double aSaw = (2.0 / std::numbers::pi) * taper * invK;
                const bool isOdd = (k & 1) != 0;
                const double triSign = (((k - 1) / 2) & 1) == 0 ? 1.0 : -1.0;
                const double aTri = isOdd ? (8.0 / (std::numbers::pi * std::numbers::pi)) * triSign * sigma * invK * invK : 0.0;
                const double aSqr = isOdd ? (4.0 / std::numbers::pi) * taper * invK : 0.0;
                for (std::size_t i = 0; i < tableSize; ++i) {
                    const double angle =
                        2.0 * std::numbers::pi * static_cast<double>(k) * static_cast<double>(i) / static_cast<double>(tableSize);
                    const double sk = std::sin(angle);
                    const double ck = std::cos(angle);
                    if (isOdd) {
                        accC[0][i] += aTri * sk;
                        accS[0][i] -= aTri * ck;
                        accC[2][i] += aSqr * sk;
                        accS[2][i] -= aSqr * ck;
                    }
                    accC[1][i] += aSaw * sk;
                    accS[1][i] -= aSaw * ck;
                }
            }
            for (std::size_t s = 0; s < 3; ++s) {
                double sumSq = 0.0;
                for (std::size_t i = 0; i < tableSize; ++i)
                    sumSq += accC[s][i] * accC[s][i];
                const double rms = std::sqrt(sumSq / static_cast<double>(tableSize));
                const double scale = rms > 1e-12 ? targetRms / rms : 1.0;
                for (std::size_t i = 0; i < tableSize; ++i) {
                    waveC[s][lvl][i] = static_cast<float>(accC[s][i] * scale);
                    waveS[s][lvl][i] = static_cast<float>(accS[s][i] * scale);
                }
                waveC[s][lvl][tableSize] = waveC[s][lvl][0];
                waveS[s][lvl][tableSize] = waveS[s][lvl][0];
            }
        }
    }
};

const CarrierTables& sharedTables()
{
    static const CarrierTables tables{};
    return tables;
}

float lookup(const CarrierTables::Table& table, std::size_t idx, float frac)
{
    return table[idx] + frac * (table[idx + 1] - table[idx]);
}

CarrierPair lookupShape(
    const CarrierTables& tables, int shapeIndex, std::size_t mip, std::size_t idx, float frac)
{
    if (shapeIndex == 0)
        return {lookup(tables.sineC, idx, frac), lookup(tables.sineS, idx, frac)};
    const auto s = static_cast<std::size_t>(shapeIndex - 1);
    return {lookup(tables.waveC[s][mip], idx, frac), lookup(tables.waveS[s][mip], idx, frac)};
}

} // namespace

RingModRates::RingModRates(double sampleRateToUse)
    : sampleRate(sampleRateToUse > 0 ? sampleRateToUse : 48000.0)
    , maxHarmonicCycle(std::min(harmonicCeilingNormalized, harmonicCeilingHz / sampleRate))
    , framesOfRest(static_cast<int>(0.08 * sampleRate))
    , framesOfTailRest(static_cast<int>(0.08 * sampleRate))
    , dcStep(static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * dcCutoffHz / sampleRate)))
{
    // Initialize shared read-only carrier wavetables now (off the sound thread).
    (void)sharedTables();

    // Design exact equiripple 90-degree phase-difference all-pass pair across [20 Hz, min(19.5 kHz, 0.44 * fs)].
    const double fMax = std::min(hilbertMaxHz, hilbertMaxNormalized * sampleRate);
    const double w1 = std::tan(std::numbers::pi * hilbertMinHz / sampleRate);
    const double w2 = std::tan(std::numbers::pi * fMax / sampleRate);
    const double kPrime = std::clamp(w1 / w2, 1e-9, 0.999999);
    const double k = std::sqrt(std::max(0.0, 1.0 - kPrime * kPrime));
    const double bigK = ellipticK(k);
    constexpr std::size_t totalPoles = 2 * hilbertSections;
    for (std::size_t i = 0; i < totalPoles; ++i) {
        const double u = (2.0 * static_cast<double>(i) + 1.0) * bigK / static_cast<double>(2 * totalPoles);
        double sn = 0.0;
        double cn = 1.0;
        ellipticSnCn(u, k, sn, cn);
        const double pole = w2 * cn / std::max(sn, 1e-15);
        const auto coeff = static_cast<float>(pole / (1.0 + pole));
        if ((i & 1) == 0)
            hilbertA[i / 2] = coeff;
        else
            hilbertB[i / 2] = coeff;
    }
}

CarrierPair RingModRates::sampleCarrier(double phase, float waveShare, double phaseInc) const
{
    const CarrierTables& tables = sharedTables();
    const double wrapped = phase - std::floor(phase);
    const double pos = wrapped * static_cast<double>(tableSize);
    const auto idx = static_cast<std::size_t>(pos) & (tableSize - 1);
    const auto frac = static_cast<float>(pos - std::floor(pos));

    const float clampedWave = std::clamp(waveShare, 0.0f, 1.0f);
    if (clampedWave == 0.0f)
        return {lookup(tables.sineC, idx, frac), lookup(tables.sineS, idx, frac)};

    // Choose the finest band-limited mip whose harmonics stay strictly below Nyquist, crossfading into the next.
    const double maxHarmonics = maxHarmonicCycle / std::max(phaseInc, 1e-7);
    std::size_t mip = mipCount - 1;
    for (std::size_t lvl = 0; lvl < mipCount; ++lvl) {
        if (static_cast<double>(mipHarmonics[lvl]) <= maxHarmonics) {
            mip = lvl;
            break;
        }
    }
    float mipBlend = 0.0f;
    std::size_t finerMip = mip;
    if (mip > 0) {
        const auto lo = static_cast<double>(mipHarmonics[mip]);
        const auto hi = static_cast<double>(mipHarmonics[mip - 1]);
        // Finish the fade before the highest partial of the finer table can fold back.
        const double fadeStart = std::max(lo, hi * maxHarmonicCycle / 0.47);
        mipBlend = static_cast<float>(std::clamp((maxHarmonics - fadeStart) / (hi - fadeStart), 0.0, 1.0));
        finerMip = mip - 1;
    }

    const float wavePos = clampedWave * 3.0f;
    const int shape0 = std::min(static_cast<int>(wavePos), 2);
    const float shapeFrac = wavePos - static_cast<float>(shape0);

    const auto evalAtMip = [&](std::size_t level) -> CarrierPair {
        const CarrierPair p0 = lookupShape(tables, shape0, level, idx, frac);
        if (shapeFrac == 0.0f)
            return p0;
        const CarrierPair p1 = lookupShape(tables, shape0 + 1, level, idx, frac);
        return {p0.c + shapeFrac * (p1.c - p0.c), p0.s + shapeFrac * (p1.s - p0.s)};
    };

    const CarrierPair coarse = evalAtMip(mip);
    if (mipBlend == 0.0f || finerMip == mip)
        return coarse;
    const CarrierPair finer = evalAtMip(finerMip);
    return {coarse.c + mipBlend * (finer.c - coarse.c), coarse.s + mipBlend * (finer.s - coarse.s)};
}

Lanes RingModRow::beginFrame(const Lanes& sound, const Lanes& amount, Lanes& heard, const RingModRates& rates)
{
    return rests.beginFrame(
        sound, amount, heard, rates.framesOfRest, rates.framesOfTailRest, [this](std::size_t lane) { forget(lane); });
}

void RingModRow::processAwakeFrame(Lanes& sound,
    const Lanes& heard,
    const Lanes& amount,
    const Lanes& awake,
    const Lanes& carrierC,
    const Lanes& carrierS,
    float wBoth,
    float wUp,
    float wDown,
    const RingModRates& rates)
{
    const bool usesHilbert = wUp != 0.0f || wDown != 0.0f;
    Lanes branchA = heard;
    Lanes branchB = heard;
    if (usesHilbert) {
        for (std::size_t sec = 0; sec < RingModRates::hilbertSections; ++sec) {
            const float ga = rates.hilbertA[sec];
            const float gb = rates.hilbertB[sec];
            Lanes& sa = stateA[sec];
            Lanes& sb = stateB[sec];
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const float va = ga * (branchA[lane] - sa[lane]);
                const float lpa = va + sa[lane];
                sa[lane] = lpa + va;
                branchA[lane] = 2.0f * lpa - branchA[lane];

                const float vb = gb * (branchB[lane] - sb[lane]);
                const float lpb = vb + sb[lane];
                sb[lane] = lpb + vb;
                branchB[lane] = 2.0f * lpb - branchB[lane];
            }
        }
    }

    const float dcStep = rates.dcStep;
    Lanes tail{};
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        if (awake[lane] == 0.0f)
            continue;
        const float c = carrierC[lane];
        const float s = carrierS[lane];
        float rawWet = 0.0f;
        if (wBoth != 0.0f)
            rawWet += wBoth * (heard[lane] * c);
        if (usesHilbert) {
            const float up = branchA[lane] * c - branchB[lane] * s;
            const float down = branchA[lane] * c + branchB[lane] * s;
            rawWet += wUp * up + wDown * down;
        }
        // Gentle 10 Hz wet-path DC blocker prevents static DC steps when carrier matches input pitch (e.g. Follow 0 st).
        dcState[lane] += dcStep * (rawWet - dcState[lane]);
        const float wet = rawWet - dcState[lane];
        const float a = amount[lane];
        if (a != 0.0f)
            sound[lane] = sound[lane] + a * (wet - sound[lane]);
        // Track both Hilbert and DC-blocker energy for clean isSilent() decay.
        float energy = std::abs(wet);
        if (usesHilbert)
            energy = std::max({energy, std::abs(branchA[lane]), std::abs(branchB[lane])});
        tail[lane] = energy;
    }

    rests.endFrame(
        awake, tail, rates.framesOfRest, rates.framesOfTailRest, [this](std::size_t lane) { forget(lane); });
}

void RingModRow::turnDown(std::span<const float, laneCount / 2> gains)
{
    for (std::size_t n = 0; n < laneCount / 2; ++n) {
        const float gain = gains[n];
        for (std::size_t sec = 0; sec < RingModRates::hilbertSections; ++sec) {
            stateA[sec][2 * n] *= gain;
            stateA[sec][2 * n + 1] *= gain;
            stateB[sec][2 * n] *= gain;
            stateB[sec][2 * n + 1] *= gain;
        }
        dcState[2 * n] *= gain;
        dcState[2 * n + 1] *= gain;
    }
}

void RingModRow::forget(std::size_t lane)
{
    for (std::size_t sec = 0; sec < RingModRates::hilbertSections; ++sec) {
        stateA[sec][lane] = 0.0f;
        stateB[sec][lane] = 0.0f;
    }
    dcState[lane] = 0.0f;
}

void RingModRow::reset()
{
    rests = {};
    for (Lanes& s : stateA)
        s.fill(0.0f);
    for (Lanes& s : stateB)
        s.fill(0.0f);
    dcState.fill(0.0f);
}

} // namespace iconsequence
