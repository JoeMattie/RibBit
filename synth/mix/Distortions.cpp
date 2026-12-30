#include "synth/mix/Distortions.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double restSeconds = 0.25;
constexpr double defaultSweetSpotHz = 525.0;
constexpr float safetyCeiling = 2.0f;

float onePole(double hz, double rate)
{
    return static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * std::min(hz, 0.45 * rate) / rate));
}

float smoothstep(float x)
{
    const float t = std::clamp(x, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/// Leaves everything below the safety ceiling exactly as it is, so clean unity and normal Volume boosts stay linear.
float safetyBound(float x, float limit)
{
    if (std::isnan(x))
        return 0.0f;
    return std::clamp(x, -limit, limit);
}

ToneCoeffs makeBell(double hz, double db, double q, double sr)
{
    const double f = std::clamp(hz, 20.0, 0.45 * sr);
    const double amp = std::pow(10.0, db / 40.0);
    const double g = std::tan(std::numbers::pi * f / sr);
    const double k = 1.0 / (q * amp);
    const double a1 = 1.0 / (1.0 + g * (g + k));
    const double a2 = g * a1;
    const double a3 = g * a2;
    return {static_cast<float>(a1), static_cast<float>(a2), static_cast<float>(a3),
            1.0f, static_cast<float>(k * (amp * amp - 1.0)), 0.0f};
}

ToneCoeffs makeLowShelf(double hz, double db, double q, double sr)
{
    const double f = std::clamp(hz, 20.0, 0.45 * sr);
    const double amp = std::pow(10.0, db / 40.0);
    const double g = std::tan(std::numbers::pi * f / sr) / std::sqrt(amp);
    const double k = 1.0 / q;
    const double a1 = 1.0 / (1.0 + g * (g + k));
    const double a2 = g * a1;
    const double a3 = g * a2;
    return {static_cast<float>(a1), static_cast<float>(a2), static_cast<float>(a3),
            1.0f, static_cast<float>(k * (amp - 1.0)), static_cast<float>(amp * amp - 1.0)};
}

ToneCoeffs makeHighShelf(double hz, double db, double q, double sr)
{
    const double f = std::clamp(hz, 20.0, 0.45 * sr);
    const double amp = std::pow(10.0, db / 40.0);
    const double g = std::tan(std::numbers::pi * f / sr) * std::sqrt(amp);
    const double k = 1.0 / q;
    const double a1 = 1.0 / (1.0 + g * (g + k));
    const double a2 = g * a1;
    const double a3 = g * a2;
    return {static_cast<float>(a1), static_cast<float>(a2), static_cast<float>(a3),
            static_cast<float>(amp * amp), static_cast<float>(k * (1.0 - amp) * amp),
            static_cast<float>(1.0 - amp * amp)};
}

ToneCoeffs makeLowPass(double hz, double q, double sr)
{
    const double f = std::clamp(hz, 20.0, 0.45 * sr);
    const double g = std::tan(std::numbers::pi * f / sr);
    const double k = 1.0 / q;
    const double a1 = 1.0 / (1.0 + g * (g + k));
    const double a2 = g * a1;
    const double a3 = g * a2;
    return {static_cast<float>(a1), static_cast<float>(a2), static_cast<float>(a3), 0.0f, 0.0f, 1.0f};
}

Lanes stepSvf(const Lanes& in, Lanes& s1, Lanes& s2, const ToneCoeffs& c)
{
    Lanes out;
    for (std::size_t l = 0; l < laneCount; ++l) {
        const float v3 = in[l] - s2[l];
        const float v1 = c.a1 * s1[l] + c.a2 * v3;
        const float v2 = s2[l] + c.a2 * s1[l] + c.a3 * v3;
        s1[l] = 2.0f * v1 - s1[l];
        s2[l] = 2.0f * v2 - s2[l];
        out[l] = c.m0 * in[l] + c.m1 * v1 + c.m2 * v2;
    }
    return out;
}

} // namespace

float HardEdge::antideriv(float x)
{
    const float c = std::min(std::max(x, -negLim), posLim);
    const float over = std::max(x - posLim, 0.0f);
    const float under = std::max(-negLim - x, 0.0f);
    return 0.5f * c * c + posLim * over + negLim * under;
}

float HardEdge::eval(float x)
{
    return std::min(std::max(x, -negLim), posLim);
}

float HardEdge::next(std::size_t lane, float x)
{
    const float fx = antideriv(x);
    const float prevX = lastX[lane];
    const float prevF = lastF[lane];
    const float dx = x - prevX;
    const float adx = std::abs(dx);
    const float safeDx = adx > 1e-4f ? dx : 1.0f;
    const float adaa = (fx - prevF) / safeDx;
    const float midVal = eval(0.5f * (x + prevX));
    lastX[lane] = x;
    lastF[lane] = fx;
    return adx > 1e-4f ? adaa : midVal;
}

DistortionRates::DistortionRates(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , momentsInFrame(HigherRate::momentsInFrame(sampleRateToUse))
    , momentsInSecond(static_cast<double>(momentsInFrame) * sampleRateToUse)
    , framesOfRest(static_cast<int>(restSeconds * sampleRateToUse))
    , tightStep(onePole(520.0, momentsInSecond))
    , preStep(onePole(9500.0, momentsInSecond))
    , coupleStep(onePole(120.0, momentsInSecond))
    , midStep(onePole(9000.0, momentsInSecond))
    , presence(makeBell(3200.0, 4.5, 0.9, sampleRateToUse))
    , fizz(makeLowPass(7500.0, 0.75, sampleRateToUse))
{
}

DistortionKnobs DistortionRates::knobsFor(
    float gainPercent, float bassPercent, float treblePercent, float scoopPercent, float sweetSpotOctaves, float volumeDb)
    const
{
    DistortionKnobs k;
    k.gain = std::clamp(gainPercent / 100.0f, 0.0f, 1.0f);
    k.dirtBlend = smoothstep(k.gain / 0.12f);
    k.firstGain = 1.0f + k.dirtBlend * (1.1f * std::pow(8.0f, k.gain) - 1.0f);
    k.firstBias = k.dirtBlend * (0.04f + 0.018f * k.firstGain);
    k.firstRest = SoftBend::of(k.firstBias);
    k.secondGain = 1.0f + k.dirtBlend * (2.6f * std::pow(6.5f, k.gain) - 1.0f);
    const float makeupDb = k.dirtBlend * (-0.5f - 7.5f * std::pow(k.gain, 0.65f) + 5.2f * (1.0f - k.gain));
    k.makeup = k.gain == 0.0f ? 1.0f : std::pow(10.0f, makeupDb / 20.0f);
    k.outGain = std::pow(10.0f, volumeDb / 20.0f);

    const double bassDb = 12.0 * (static_cast<double>(bassPercent) / 50.0 - 1.0);
    const double trebleDb = 12.0 * (static_cast<double>(treblePercent) / 50.0 - 1.0);
    const double scoopDb = scoopPercent >= 0.0f ? -18.0 * (static_cast<double>(scoopPercent) / 100.0)
                                                : -10.0 * (static_cast<double>(scoopPercent) / 100.0);
    k.hasBass = std::abs(bassDb) > 1e-3;
    k.hasTreble = std::abs(trebleDb) > 1e-3;
    k.hasScoop = std::abs(scoopDb) > 1e-3;
    if (k.hasBass)
        k.bass = makeLowShelf(115.0, bassDb, 0.72, sampleRate);
    if (k.hasTreble)
        k.treble = makeHighShelf(2600.0, trebleDb, 0.72, sampleRate);
    if (k.hasScoop) {
        const double sweetHz = defaultSweetSpotHz * std::exp2(static_cast<double>(sweetSpotOctaves));
        k.scoop = makeBell(sweetHz, scoopDb, 0.85, sampleRate);
    }
    return k;
}

void Distortions::letThrough(Stretch& stretch, std::span<const DistortionKnobs> knobs, const DistortionRates& rates)
{
    for (std::size_t start = 0; start < knobs.size();) {
        std::array<Lanes, mostFrames> room;
        const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, knobs.size() - start),
            std::span(stretch.inside).subspan(start, knobs.size() - start), room, rates.framesOfRest,
            [this, &knobs, start](std::size_t lane) { forget(lane, knobs[start]); });
        const std::span<const Lanes> heard = std::span(room).first(frames);
        const std::span<const DistortionKnobs> partKnobs = knobs.subspan(start, frames);
        std::array<Lanes, mostFrames> throughRoom;
        const std::span<Lanes> through = std::span(throughRoom).first(frames);
        higherRate.letThrough(
            heard, through, rates.momentsInFrame, [&](std::span<Lanes> moments) { runCore(moments, partKnobs, rates); });
        runToneStack(through, partKnobs, rates);

        const Lanes awake = rests.awake(rates.framesOfRest);
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const Lanes before = stretch.sounds[start + frame];
            const Lanes inside = stretch.inside[start + frame];
            const Lanes amount = stretch.amounts[start + frame];
            const Lanes clean = heard[frame];
            const Lanes delayedClean = dryDelay[dryIndex];
            dryDelay[dryIndex] = clean;
            dryIndex = (dryIndex + 1) % dryDelay.size();
            const Lanes processed = through[frame];
            Lanes result;
            for (std::size_t l = 0; l < laneCount; ++l) {
                const float wet = awake[l] * processed[l];
                const float inEffect = delayedClean[l] + amount[l] * (wet - delayedClean[l]);
                const float mixed = clean[l] + inside[l] * (inEffect - clean[l]);
                result[l] = inside[l] != 0 ? mixed : before[l];
            }
            stretch.sounds[start + frame] = result;
        }
        start += frames;
    }
}

void Distortions::runCore(std::span<Lanes> moments, std::span<const DistortionKnobs> knobs, const DistortionRates& rates)
{
    const bool anyDirt = std::ranges::any_of(knobs, [](const DistortionKnobs& k) { return k.gain > 1e-5f; });
    if (!anyDirt)
        return;

    CoreState now = core;
    const float lTight = rates.tightStep;
    const float lPre = rates.preStep;
    const float lCouple = rates.coupleStep;
    const float lMid = rates.midStep;

    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const DistortionKnobs& k = knobs[frame];
        const float thin = 0.90f * k.dirtBlend;
        for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
            const Lanes in = moment;
            Lanes out;
            for (std::size_t l = 0; l < laneCount; ++l) {
                const float x = in[l];
                now.low[l] += lTight * (x - now.low[l]);
                const float tightened = x - thin * now.low[l];
                now.pre[l] += lPre * (tightened - now.pre[l]);
                const float v1 = k.firstGain * now.pre[l] + k.firstBias;
                const float s1 = now.stage1.next(l, v1) - k.firstRest;
                now.couple[l] += lCouple * (s1 - now.couple[l]);
                now.mid[l] += lMid * ((s1 - now.couple[l]) - now.mid[l]);
                const float s2 = now.stage2.next(l, k.secondGain * now.mid[l]);
                out[l] = x + k.dirtBlend * (s2 * k.makeup - x);
            }
            moment = out;
        }
    }
    core = now;
}

void Distortions::runToneStack(
    std::span<Lanes> sound, std::span<const DistortionKnobs> knobs, const DistortionRates& rates)
{
    SvfState bass = bassFilter;
    SvfState treble = trebleFilter;
    SvfState scoop = scoopFilter;
    SvfState presence = presenceFilter;
    SvfState fizz = fizzFilter;

    for (std::size_t frame = 0; frame < sound.size(); ++frame) {
        const DistortionKnobs& k = knobs[frame];
        Lanes s = sound[frame];
        if (k.hasBass)
            s = stepSvf(s, bass.ic1, bass.ic2, k.bass);
        if (k.hasTreble)
            s = stepSvf(s, treble.ic1, treble.ic2, k.treble);
        if (k.hasScoop)
            s = stepSvf(s, scoop.ic1, scoop.ic2, k.scoop);
        if (k.dirtBlend > 1e-5f) {
            const Lanes bright = stepSvf(s, presence.ic1, presence.ic2, rates.presence);
            const Lanes tamed = stepSvf(bright, fizz.ic1, fizz.ic2, rates.fizz);
            for (std::size_t l = 0; l < laneCount; ++l)
                s[l] += k.dirtBlend * (tamed[l] - s[l]);
        }
        for (std::size_t l = 0; l < laneCount; ++l)
            s[l] = safetyBound(s[l] * k.outGain, safetyCeiling);
        sound[frame] = s;
    }

    bassFilter = bass;
    trebleFilter = treble;
    scoopFilter = scoop;
    presenceFilter = presence;
    fizzFilter = fizz;
}

void Distortions::forget(std::size_t lane, const DistortionKnobs& knobs)
{
    higherRate.forget(lane);
    for (Lanes& slot : dryDelay)
        slot[lane] = 0;
    core.low[lane] = 0;
    core.pre[lane] = 0;
    core.couple[lane] = 0;
    core.mid[lane] = 0;
    core.stage1.startAt(lane, knobs.firstBias);
    core.stage2.forget(lane);
    bassFilter.forget(lane);
    trebleFilter.forget(lane);
    scoopFilter.forget(lane);
    presenceFilter.forget(lane);
    fizzFilter.forget(lane);
}

void Distortions::reset()
{
    rests = {};
    dryIndex = 0;
    for (std::size_t lane = 0; lane < laneCount; ++lane)
        forget(lane, DistortionKnobs{});
}

bool Distortions::isSilent(const DistortionRates& rates) const
{
    return rests.isAllAtRest(rates.framesOfRest);
}

} // namespace iconsequence
