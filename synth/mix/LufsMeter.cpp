#include "synth/mix/LufsMeter.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double hopSeconds = 0.1;
constexpr double lufsOffset = -0.691;
constexpr double tinyState = 1e-24;
constexpr double absoluteGatePower = 1.1724653048251013e-7; // 10^((-70.0 + 0.691) / 10)
constexpr double relativeGateRatio = 0.1;                   // 10^(-10.0 / 10)

int framesPerHop(double sampleRate)
{
    return std::max(1, static_cast<int>(std::lround(hopSeconds * sampleRate)));
}

bool isBlockAllZero(StereoBlock sound) noexcept
{
    for (std::size_t i = 0; i < sound.left.size(); ++i)
        if (sound.left[i] != 0.0f || sound.right[i] != 0.0f)
            return false;
    return true;
}

} // namespace

KWeightingFilter::KWeightingFilter(double sampleRate)
{
    const double safeRate = std::max(sampleRate, 100.0);

    // Stage 1: ITU-R BS.1770-4 head-acoustics high-shelf pre-filter (bilinear transform for any sample rate).
    constexpr double shelfFreq = 1681.974450955533;
    constexpr double shelfGainDb = 3.999843853973347;
    constexpr double shelfQ = 0.7071752369554196;
    const double f1 = std::min(shelfFreq, 0.45 * safeRate);
    const double k1 = std::tan(std::numbers::pi * f1 / safeRate);
    const double vh = std::pow(10.0, shelfGainDb / 20.0);
    const double vb = std::pow(vh, 0.4996667741545416);
    const double a0_1 = 1.0 + k1 / shelfQ + k1 * k1;
    stage1 = {
        .b0 = (vh + vb * k1 / shelfQ + k1 * k1) / a0_1,
        .b1 = 2.0 * (k1 * k1 - vh) / a0_1,
        .b2 = (vh - vb * k1 / shelfQ + k1 * k1) / a0_1,
        .a1 = 2.0 * (k1 * k1 - 1.0) / a0_1,
        .a2 = (1.0 - k1 / shelfQ + k1 * k1) / a0_1,
    };

    // Stage 2: ITU-R BS.1770-4 RLB high-pass weighting filter.
    constexpr double hpFreq = 38.13547087602444;
    constexpr double hpQ = 0.5003270373238773;
    const double f2 = std::min(hpFreq, 0.45 * safeRate);
    const double k2 = std::tan(std::numbers::pi * f2 / safeRate);
    const double a0_2 = 1.0 + k2 / hpQ + k2 * k2;
    stage2 = {
        .b0 = 1.0,
        .b1 = -2.0,
        .b2 = 1.0,
        .a1 = 2.0 * (k2 * k2 - 1.0) / a0_2,
        .a2 = (1.0 - k2 / hpQ + k2 * k2) / a0_2,
    };
}

double KWeightingFilter::tick(const Biquad& c, State& s, double x) noexcept
{
    const double y = c.b0 * x + s.z1;
    s.z1 = c.b1 * x - c.a1 * y + s.z2;
    s.z2 = c.b2 * x - c.a2 * y;
    return y;
}

double KWeightingFilter::processFrame(float left, float right) noexcept
{
    const double yl = tick(stage2, left2, tick(stage1, left1, static_cast<double>(left)));
    const double yr = tick(stage2, right2, tick(stage1, right1, static_cast<double>(right)));
    return yl * yl + yr * yr;
}

void KWeightingFilter::reset() noexcept
{
    left1 = {};
    left2 = {};
    right1 = {};
    right2 = {};
}

void KWeightingFilter::flushTiny() noexcept
{
    for (State* s : {&left1, &left2, &right1, &right2}) {
        if (std::abs(s->z1) < tinyState)
            s->z1 = 0;
        if (std::abs(s->z2) < tinyState)
            s->z2 = 0;
    }
}

bool KWeightingFilter::isSilent() const noexcept
{
    return left1.z1 == 0 && left1.z2 == 0 && left2.z1 == 0 && left2.z2 == 0 && right1.z1 == 0 && right1.z2 == 0
        && right2.z1 == 0 && right2.z2 == 0;
}

ShortTermLufs::ShortTermLufs(double sampleRate) : filter(sampleRate), hopFrames(framesPerHop(sampleRate)) {}

void ShortTermLufs::add(StereoBlock sound) noexcept
{
    if (sound.left.empty())
        return;
    if (silent && isBlockAllZero(sound))
        return;
    silent = false;

    for (std::size_t i = 0; i < sound.left.size(); ++i) {
        currentEnergy += filter.processFrame(sound.left[i], sound.right[i]);
        if (++currentFrames == hopFrames)
            finishHop();
    }
    filter.flushTiny();
    if (latest <= lufsSilent && currentEnergy == 0 && filter.isSilent()) {
        const bool allHopsZero = std::ranges::all_of(hops, [](double e) { return e == 0; });
        if (allHopsZero)
            silent = true;
    }
}

void ShortTermLufs::finishHop() noexcept
{
    hops[nextHop] = currentEnergy;
    nextHop = (nextHop + 1) % hopCount;
    currentEnergy = 0;
    currentFrames = 0;

    double totalEnergy = 0;
    for (const double energy : hops)
        totalEnergy += energy;
    const double meanSquare = totalEnergy / static_cast<double>(hopCount * static_cast<std::size_t>(hopFrames));
    if (meanSquare <= absoluteGatePower) {
        latest = lufsSilent;
    } else {
        const double lufsValue = lufsOffset + 10.0 * std::log10(meanSquare);
        latest = lufsValue < lufsAbsoluteGate ? lufsSilent : static_cast<float>(lufsValue);
    }
}

void ShortTermLufs::reset() noexcept
{
    filter.reset();
    hops.fill(0);
    nextHop = 0;
    currentEnergy = 0;
    currentFrames = 0;
    latest = lufsSilent;
    silent = true;
}

IntegratedLufs::IntegratedLufs(double sampleRate) : filter(sampleRate), hopFrames(framesPerHop(sampleRate)) {}

void IntegratedLufs::add(StereoBlock sound)
{
    for (std::size_t i = 0; i < sound.left.size(); ++i) {
        const float l = sound.left[i];
        const float r = sound.right[i];
        samplePeak = std::max({samplePeak, std::abs(l), std::abs(r)});
        currentEnergy += filter.processFrame(l, r);
        if (++currentFrames == hopFrames) {
            hopEnergies.push_back(currentEnergy);
            currentEnergy = 0;
            currentFrames = 0;
        }
    }
    filter.flushTiny();
}

ExportLoudness IntegratedLufs::finish(double gainDecibels) const
{
    ExportLoudness result;
    if (samplePeak > 0.0f)
        result.samplePeakDbfs = 20.0 * std::log10(static_cast<double>(samplePeak)) + gainDecibels;

    if (hopEnergies.size() < hopsPerBlock)
        return result;

    const double gainSq = std::pow(10.0, gainDecibels / 10.0);
    const double blockScale = gainSq / static_cast<double>(hopsPerBlock * static_cast<std::size_t>(hopFrames));
    const std::size_t blockCount = hopEnergies.size() - hopsPerBlock + 1;

    // Pass 1: absolute gate (-70 LUFS).
    double absSum = 0;
    std::size_t absCount = 0;
    for (std::size_t j = 0; j < blockCount; ++j) {
        const double z = (hopEnergies[j] + hopEnergies[j + 1] + hopEnergies[j + 2] + hopEnergies[j + 3]) * blockScale;
        if (z > absoluteGatePower) {
            absSum += z;
            ++absCount;
        }
    }
    if (absCount == 0)
        return result;

    // Pass 2: relative gate (-10 LU below ungated mean of blocks passing absolute gate).
    const double relativeThreshold = (absSum / static_cast<double>(absCount)) * relativeGateRatio;
    double relSum = 0;
    std::size_t relCount = 0;
    for (std::size_t j = 0; j < blockCount; ++j) {
        const double z = (hopEnergies[j] + hopEnergies[j + 1] + hopEnergies[j + 2] + hopEnergies[j + 3]) * blockScale;
        if (z > absoluteGatePower && z > relativeThreshold) {
            relSum += z;
            ++relCount;
        }
    }
    if (relCount == 0)
        return result;

    const double meanRel = relSum / static_cast<double>(relCount);
    result.integratedLufs = lufsOffset + 10.0 * std::log10(meanRel);
    return result;
}

void IntegratedLufs::reset()
{
    filter.reset();
    hopEnergies.clear();
    currentEnergy = 0;
    currentFrames = 0;
    samplePeak = 0;
}

} // namespace iconsequence
