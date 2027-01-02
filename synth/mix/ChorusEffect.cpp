#include "synth/mix/ChorusEffect.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02;
constexpr double maxBufferSeconds = 0.025;
constexpr double tailDecaySeconds = 0.055;
constexpr double restSeconds = 0.2;
constexpr float maxSweepMs = 6.5f;
constexpr double warmCutoffHz = 4800.0;
constexpr float warmDamping = std::numbers::sqrt2_v<float>;
constexpr float silenceFloor = 1e-6f;
constexpr float denormalFloor = 1e-18f;

/// Base center delays in milliseconds, gently staggered across the 8 voices to avoid static comb peaks.
constexpr std::array<float, ChorusEffect::maxVoices> baseDelayMs{
    10.0f, 11.7f, 8.9f, 13.1f, 9.4f, 12.4f, 8.3f, 13.8f};

/// Symmetric stereo pan positions in [-1, 1] for each active voice count (1..8).
constexpr std::array<std::array<float, ChorusEffect::maxVoices>, ChorusEffect::maxVoices> voicePanTable{{
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {-0.85f, 0.85f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, -0.90f, 0.90f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {-0.95f, 0.95f, -0.35f, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, -0.95f, 0.95f, -0.50f, 0.50f, 0.0f, 0.0f, 0.0f},
    {-0.95f, 0.95f, -0.60f, 0.60f, -0.22f, 0.22f, 0.0f, 0.0f},
    {0.0f, -0.95f, 0.95f, -0.65f, 0.65f, -0.32f, 0.32f, 0.0f},
    {-0.95f, 0.95f, -0.68f, 0.68f, -0.41f, 0.41f, -0.14f, 0.14f},
}};

std::size_t nextPowerOfTwo(std::size_t value)
{
    std::size_t size = 1;
    while (size < value)
        size <<= 1;
    return size;
}

double withoutWholes(double phase)
{
    return phase - std::floor(phase);
}

/// Deterministic, fast sin(2 * pi * cycles) with peak error below 3e-6 across all inputs.
float fastSineCycles(double cycles)
{
    double u = cycles - std::floor(cycles + 0.5);
    if (u > 0.25)
        u = 0.5 - u;
    else if (u < -0.25)
        u = -0.5 - u;
    const float t = static_cast<float>(2.0 * std::numbers::pi * u);
    const float t2 = t * t;
    constexpr float c3 = -1.0f / 6.0f;
    constexpr float c5 = 1.0f / 120.0f;
    constexpr float c7 = -1.0f / 5040.0f;
    constexpr float c9 = 1.0f / 362880.0f;
    return t * (1.0f + t2 * (c3 + t2 * (c5 + t2 * (c7 + t2 * c9))));
}

/// Four adjacent samples give a cubic interpolation at the moving read position.
float readCubic(const float* ring, std::size_t mask, std::size_t writeIndex, float delaySamples)
{
    const auto whole = static_cast<std::size_t>(delaySamples);
    const float frac = delaySamples - static_cast<float>(whole);
    const float y0 = ring[(writeIndex - (whole - 1)) & mask];
    const float y1 = ring[(writeIndex - whole) & mask];
    const float y2 = ring[(writeIndex - (whole + 1)) & mask];
    const float y3 = ring[(writeIndex - (whole + 2)) & mask];
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * frac + c2) * frac + c1) * frac + y1;
}

float cleanSample(float sample)
{
    return std::isfinite(sample) ? sample : 0.0f;
}

float flushTiny(float value)
{
    return std::abs(value) < denormalFloor ? 0.0f : value;
}

} // namespace

ChorusEffect::ChorusEffect(double sampleRateToUse) : ChorusEffect(sampleRateToUse, fullLevel, trackCount, false) {}

ChorusEffect::ChorusEffect(double sampleRateToUse, float levelOfZero, std::size_t maxTracks, bool fadesIn)
    : sampleRate(sampleRateToUse)
    , zeroDecibels(levelOfZero > 0.0f ? levelOfZero : fullLevel)
    , invZeroDecibels(1.0f / zeroDecibels)
    , trackCapacity(std::clamp<std::size_t>(maxTracks, 1, trackCount))
    , ringSize(nextPowerOfTwo(static_cast<std::size_t>(std::ceil(maxBufferSeconds * sampleRateToUse)) + 16))
    , ringMask(ringSize - 1)
    , moveFrames(std::max(1, static_cast<int>(moveSeconds * sampleRateToUse)))
    , framesUntilTailQuiet(static_cast<int>(std::ceil((maxBufferSeconds + tailDecaySeconds) * sampleRateToUse)))
    , framesUntilRest(std::max(1, static_cast<int>(restSeconds * sampleRateToUse)))
    , maxSweepFrames(static_cast<float>(maxSweepMs * 0.001 * sampleRateToUse))
    , minDelayFrames(2.0f)
    , maxDelayFrames(static_cast<float>(ringSize - 4))
    , quietFrames(framesUntilRest)
    , delayLeft(trackCapacity * ringSize, 0.0f)
    , delayRight(trackCapacity * ringSize, 0.0f)
    , writePos(trackCapacity, 0)
    , tailQuietFrames(trackCapacity, framesUntilTailQuiet)
    , warmState(trackCapacity)
    , bassSplits((trackCapacity + 3) / 4)
{
    for (std::size_t v = 0; v < maxVoices; ++v)
        baseDelayFrames[v] = static_cast<float>(baseDelayMs[v] * 0.001 * sampleRate);

    const double clampedCutoff = std::min(warmCutoffHz, 0.42 * sampleRate);
    const float g = static_cast<float>(std::tan(std::numbers::pi * clampedCutoff / sampleRate));
    warmA1 = 1.0f / (1.0f + g * (g + warmDamping));
    warmA2 = g * warmA1;
    warmA3 = g * warmA2;

    splitOctaves.jumpTo(std::log2(static_cast<float>(ChorusBass::lowest)));
    set(settings);
    arrive();
    if (fadesIn)
        leave();
}

void ChorusEffect::set(const HeardChorus& wanted)
{
    if (wanted.sync != settings.sync || (wanted.sync && wanted.steps != settings.steps))
        changingClock = !isSilent();
    settings = wanted;
    const float speedHz = withinRange<ChorusSpeed>(wanted.speed, 100).now;
    roundLength = {.sync = wanted.sync,
        .twelfths = wanted.steps.twelfths(),
        .frames = sampleRate / static_cast<double>(speedHz),
        .isOfWholeSong = true};
    rounds.follow(roundLength);

    depth.follow(shareOf(withinRange<ChorusDepth>(wanted.depth)), moveFrames);
    stereo.follow(shareOf(withinRange<ChorusStereo>(wanted.stereo)), moveFrames);
    mix.follow(shareOf(withinRange<ChorusMix>(wanted.mix)), moveFrames);
    warmBlend.moveTo(wanted.warm ? 1.0f : 0.0f, moveFrames);

    const bool bassOn = wanted.cleanBass.now > 0.0f;
    if (bassOn) {
        const float octaves = std::log2(withinRange<ChorusBass>(wanted.cleanBass).now);
        if (cleanBass.isStill() && cleanBass.now() == 0.0f)
            splitOctaves.jumpTo(octaves);
        else
            splitOctaves.follow({octaves, wanted.cleanBass.slides}, moveFrames);
    }
    cleanBass.moveTo(bassOn ? 1.0f : 0.0f, moveFrames);

    const int count = std::clamp(
        static_cast<int>(std::lround(withinRange<ChorusVoices>(wanted.voices).now)), 1, static_cast<int>(maxVoices));
    const auto countIndex = static_cast<std::size_t>(count - 1);
    for (std::size_t v = 0; v < maxVoices; ++v) {
        const bool active = v < static_cast<std::size_t>(count);
        const bool wasSilent = voiceGain[v].isStill() && voiceGain[v].now() == 0.0f;
        voiceGain[v].moveTo(active ? 1.0f : 0.0f, moveFrames);
        if (active) {
            const float targetPhase = static_cast<float>(v) / static_cast<float>(count);
            const float targetPan = voicePanTable[countIndex][v];
            if (isNew || wasSilent) {
                voicePhase[v].jumpTo(targetPhase);
                voicePan[v].jumpTo(targetPan);
            } else {
                voicePhase[v].moveTo(targetPhase, moveFrames);
                voicePan[v].moveTo(targetPan, moveFrames);
            }
        }
    }
}

void ChorusEffect::moveAmounts(const Amounts& amounts)
{
    for (std::size_t track = 0; track < trackCapacity; ++track) {
        const float amount = std::clamp(amounts[track].now, 0.0f, 1.0f);
        const float entering = amount > 0.0f ? 1.0f : 0.0f;
        if (isNew) {
            amountOf[track].jumpTo(amount);
            wetIn[track].jumpTo(entering);
        } else if (isIn) {
            amountOf[track].follow({amount, amounts[track].slides}, moveFrames);
            wetIn[track].moveTo(entering, moveFrames);
        } else {
            amountOf[track].moveTo(amount, moveFrames);
            wetIn[track].moveTo(entering, moveFrames);
        }
    }
    isNew = false;
}

void ChorusEffect::follow(const HeardChorus& chorus, const Amounts& amounts, double stepFramesNow)
{
    stepFrames = stepFramesNow >= 1.0 ? stepFramesNow : 1.0;
    if (chorus != settings)
        set(chorus);
    if (!isAnyUsed())
        arrive();
    moveAmounts(amounts);
    isIn = true;
}

void ChorusEffect::leave()
{
    if (!isIn && !isNew)
        return;
    isIn = false;
    moveAmounts({});
}

void ChorusEffect::arrive()
{
    for (SmoothGain* value : {&depth, &stereo, &mix, &warmBlend, &cleanBass, &splitOctaves})
        value->arrive();
    for (std::size_t v = 0; v < maxVoices; ++v) {
        voiceGain[v].arrive();
        voicePhase[v].arrive();
        voicePan[v].arrive();
    }
    for (std::size_t track = 0; track < trackCapacity; ++track) {
        amountOf[track].arrive();
        wetIn[track].arrive();
    }
    rounds.startAfresh();
    changingClock = false;
    phaseOffset.jumpTo(0);
    if (!isAnyUsed()) {
        clearAllTracks();
        freePhase = 0.0;
        quietFrames = framesUntilRest;
    }
}

void ChorusEffect::startAfresh()
{
    rounds.startAfresh();
    changingClock = false;
    phaseOffset.jumpTo(0);
    freePhase = 0.0;
    quietFrames = framesUntilRest;
}

void ChorusEffect::clearTrack(std::size_t track)
{
    const std::size_t offset = track * ringSize;
    std::fill_n(delayLeft.begin() + static_cast<std::ptrdiff_t>(offset), ringSize, 0.0f);
    std::fill_n(delayRight.begin() + static_cast<std::ptrdiff_t>(offset), ringSize, 0.0f);
    writePos[track] = 0;
    tailQuietFrames[track] = framesUntilTailQuiet;
    warmState[track].clear();
    const std::size_t group = track / 4;
    const std::size_t laneBase = (track % 4) * 2;
    bassSplits[group].turnDown(laneBase, 0.0f);
    bassSplits[group].turnDown(laneBase + 1, 0.0f);
}

void ChorusEffect::clearAllTracks()
{
    std::ranges::fill(delayLeft, 0.0f);
    std::ranges::fill(delayRight, 0.0f);
    std::ranges::fill(writePos, std::size_t{0});
    std::ranges::fill(tailQuietFrames, framesUntilTailQuiet);
    for (WarmState& state : warmState)
        state.clear();
    for (BassSplit& split : bassSplits)
        split = {};
}

bool ChorusEffect::isTrackUsed(std::size_t track) const
{
    return !amountOf[track].isStill() || amountOf[track].now() != 0.0f || !wetIn[track].isStill()
        || wetIn[track].now() != 0.0f;
}

bool ChorusEffect::isAnyUsed() const
{
    for (std::size_t track = 0; track < trackCapacity; ++track)
        if (isTrackUsed(track))
            return true;
    return false;
}

bool ChorusEffect::goesByPlace() const
{
    return isAnyUsed();
}

bool ChorusEffect::isSilent() const
{
    for (std::size_t track = 0; track < trackCapacity; ++track)
        if (tailQuietFrames[track] < framesUntilTailQuiet)
            return false;
    return std::ranges::all_of(bassSplits, &BassSplit::isSilent);
}

bool ChorusEffect::isAtRest() const
{
    if (!isSilent())
        return false;
    if (!isAnyUsed())
        return true;
    return quietFrames >= framesUntilRest;
}

bool ChorusEffect::hasInputSound(const TrackBlocks& tracks, int frame) const
{
    const auto at = static_cast<std::size_t>(frame);
    for (std::size_t track = 0; track < trackCapacity; ++track)
        if (isTrackUsed(track) && !tracks[track].left.empty()
            && (tracks[track].left[at] != 0.0f || tracks[track].right[at] != 0.0f))
            return true;
    return false;
}

ChorusEffect::FrameKnobs ChorusEffect::nextFrameKnobs(
    const std::optional<PlaceInPattern>& place, int frame, bool isHeard)
{
    FrameKnobs out;
    const float depthNow = depth.next();
    const float stereoNow = stereo.next();
    const float mixNow = mix.next();
    out.warmBlend = warmBlend.next();
    out.cleanBass = cleanBass.next();
    const float octavesNow = splitOctaves.next();
    if (out.cleanBass > 0.0f)
        out.split = BassSplit::Point::at(octavesNow, sampleRate);

    if (mixNow <= 0.0f) {
        out.dryGain = 1.0f;
        out.wetGain = 0.0f;
    } else if (mixNow >= 1.0f) {
        out.dryGain = 0.0f;
        out.wetGain = 1.0f;
    } else {
        const float angle = mixNow * (0.5f * std::numbers::pi_v<float>);
        out.dryGain = std::cos(angle);
        out.wetGain = std::sin(angle);
    }

    double phaseNow = 0.0;
    double phaseNext = 0.0;
    float phaseOver = 0.0f;
    if (place) {
        const double waySign = place->direction == PlayDirection::forwards ? 1.0 : -1.0;
        const RoundsInSong::Place at = rounds.at(*place, frame);
        phaseNow = withoutWholes(waySign * at.now.share);
        if (at.over != 0.0 && at.next) {
            phaseNext = withoutWholes(waySign * at.next->share);
            phaseOver = static_cast<float>(at.over);
        }
        // Changing clocks can move a delay tap by several milliseconds in one sample.
        // Start at the previous phase, then catch up along the shorter arc.
        if (changingClock) {
            phaseOffset.jumpTo(static_cast<float>(std::remainder(freePhase - phaseNow, 1.0)));
            phaseOffset.moveTo(0, moveFrames);
            changingClock = false;
        }
        const double offset = phaseOffset.next();
        phaseNow += offset;
        phaseNext += offset;
        freePhase = withoutWholes(phaseNow + place->ticks.perFrame() / at.now.ticks);
        quietFrames = 0;
    } else {
        phaseNow = freePhase;
        const double roundFrames = settings.sync ? settings.steps.of(stepFrames) : roundLength.frames;
        freePhase = withoutWholes(freePhase + 1.0 / std::max(roundFrames, 1.0));
        quietFrames = isHeard ? 0 : std::min(quietFrames + 1, framesUntilRest);
        if (quietFrames >= framesUntilRest)
            freePhase = 0.0;
    }

    std::array<float, maxVoices> weights{};
    std::array<float, maxVoices> phases{};
    std::array<float, maxVoices> pans{};
    float weightSum = 0.0f;
    float weightSqSum = 0.0f;
    std::size_t activeCount = 0;
    for (std::size_t v = 0; v < maxVoices; ++v) {
        const float w = voiceGain[v].next();
        const float ph = voicePhase[v].next();
        const float pn = voicePan[v].next();
        weights[v] = w;
        phases[v] = ph;
        pans[v] = pn;
        if (w > 0.0f) {
            activeCount = v + 1;
            weightSum += w;
            weightSqSum += w * w;
        }
    }
    out.activeVoices = activeCount;
    const float norm = weightSqSum > 1e-6f ? 1.0f / std::sqrt(weightSqSum) : 0.0f;
    const float sweepFrames = depthNow * maxSweepFrames;
    const double stereoPhaseHalf = 0.25 * static_cast<double>(stereoNow) / std::max(1.0, static_cast<double>(weightSum));

    for (std::size_t v = 0; v < activeCount; ++v) {
        const float w = weights[v];
        if (w <= 0.0f) {
            out.gainL[v] = 0.0f;
            out.gainR[v] = 0.0f;
            out.delayL[v] = baseDelayFrames[v];
            out.delayR[v] = baseDelayFrames[v];
            continue;
        }
        const double voiceBasePhase = static_cast<double>(phases[v]);
        float lfoL = fastSineCycles(phaseNow + voiceBasePhase - stereoPhaseHalf);
        float lfoR = stereoNow == 0.0f ? lfoL : fastSineCycles(phaseNow + voiceBasePhase + stereoPhaseHalf);
        if (phaseOver != 0.0f) {
            const float nextL = fastSineCycles(phaseNext + voiceBasePhase - stereoPhaseHalf);
            const float nextR = stereoNow == 0.0f ? nextL : fastSineCycles(phaseNext + voiceBasePhase + stereoPhaseHalf);
            lfoL = std::lerp(lfoL, nextL, phaseOver);
            lfoR = std::lerp(lfoR, nextR, phaseOver);
        }
        out.delayL[v] = std::clamp(baseDelayFrames[v] + sweepFrames * lfoL, minDelayFrames, maxDelayFrames);
        out.delayR[v] = std::clamp(baseDelayFrames[v] + sweepFrames * lfoR, minDelayFrames, maxDelayFrames);

        const float effPan = stereoNow * pans[v];
        if (effPan == 0.0f) {
            out.gainL[v] = w * norm;
            out.gainR[v] = w * norm;
        } else {
            const float panAngle = (effPan + 1.0f) * (0.25f * std::numbers::pi_v<float>);
            const float scale = w * norm * std::numbers::sqrt2_v<float>;
            out.gainL[v] = scale * std::cos(panAngle);
            out.gainR[v] = scale * std::sin(panAngle);
        }
    }
    return out;
}

void ChorusEffect::processChunk(const TrackBlocks& tracks,
    int startFrame,
    std::size_t count,
    const std::array<FrameKnobs, chunkFrames>& knobs)
{
    bool anyBass = false;
    for (std::size_t i = 0; i < count; ++i) {
        if (knobs[i].cleanBass > 0.0f) {
            anyBass = true;
            break;
        }
    }
    if (!anyBass) {
        for (BassSplit& split : bassSplits)
            split = {};
    }

    const std::size_t groupCount = bassSplits.size();
    for (std::size_t group = 0; group < groupCount; ++group) {
        const std::size_t firstTrack = group * 4;
        const std::size_t endTrack = std::min(firstTrack + 4, trackCapacity);

        std::array<bool, 4> processTrack{};
        bool anyGroupProcess = false;
        for (std::size_t t = firstTrack; t < endTrack; ++t) {
            const std::size_t slot = t - firstTrack;
            const bool used = isTrackUsed(t);
            if (!used) {
                if (tailQuietFrames[t] < framesUntilTailQuiet)
                    clearTrack(t);
                continue;
            }
            bool hasAudio = tailQuietFrames[t] < framesUntilTailQuiet;
            if (!hasAudio && !tracks[t].left.empty()) {
                for (std::size_t i = 0; i < count; ++i) {
                    const auto idx = static_cast<std::size_t>(startFrame) + i;
                    if (tracks[t].left[idx] != 0.0f || tracks[t].right[idx] != 0.0f) {
                        hasAudio = true;
                        break;
                    }
                }
            }
            if (!hasAudio) {
                // Track is completely silent and tail has already decayed; only advance amount smoothers.
                for (std::size_t i = 0; i < count; ++i) {
                    amountOf[t].next();
                    wetIn[t].next();
                }
                continue;
            }
            processTrack[slot] = true;
            anyGroupProcess = true;
        }
        if (!anyGroupProcess)
            continue;

        std::array<BassSplit::Parts, chunkFrames> splitParts{};
        if (anyBass) {
            std::array<Lanes, chunkFrames> splitIn{};
            std::array<Lanes, chunkFrames> splitShares{};
            std::array<BassSplit::Point, chunkFrames> splitPoints{};
            for (std::size_t i = 0; i < count; ++i) {
                const auto idx = static_cast<std::size_t>(startFrame) + i;
                splitPoints[i] = knobs[i].split;
                for (std::size_t t = firstTrack; t < endTrack; ++t) {
                    const std::size_t slot = t - firstTrack;
                    if (!processTrack[slot] || tracks[t].left.empty())
                        continue;
                    splitIn[i][2 * slot] = cleanSample(tracks[t].left[idx]);
                    splitIn[i][2 * slot + 1] = cleanSample(tracks[t].right[idx]);
                    splitShares[i][2 * slot] = knobs[i].cleanBass;
                    splitShares[i][2 * slot + 1] = knobs[i].cleanBass;
                }
            }
            bassSplits[group].letThrough(std::span(splitIn).first(count),
                std::span(splitShares).first(count),
                std::span(splitPoints).first(count),
                std::span(splitParts).first(count));
        }

        for (std::size_t t = firstTrack; t < endTrack; ++t) {
            const std::size_t slot = t - firstTrack;
            if (!processTrack[slot] || tracks[t].left.empty())
                continue;
            float* const ringL = delayLeft.data() + t * ringSize;
            float* const ringR = delayRight.data() + t * ringSize;
            std::size_t wp = writePos[t];
            WarmState warm = warmState[t];
            int quiet = tailQuietFrames[t];
            const std::span<float> blockL = tracks[t].left;
            const std::span<float> blockR = tracks[t].right;

            for (std::size_t i = 0; i < count; ++i) {
                const auto idx = static_cast<std::size_t>(startFrame) + i;
                const FrameKnobs& k = knobs[i];
                const float amount = amountOf[t].next();
                const float inLevel = wetIn[t].next();
                const float smoothIn = inLevel * inLevel * (3.0f - 2.0f * inLevel);
                const float rawL = blockL[idx];
                const float rawR = blockR[idx];
                const float inL = cleanSample(rawL);
                const float inR = cleanSample(rawR);

                float feedL = inL;
                float feedR = inR;
                float keptBass = 0.0f;
                if (k.cleanBass > 0.0f) {
                    const float bothL = splitParts[i].both[2 * slot];
                    const float bothR = splitParts[i].both[2 * slot + 1];
                    const float bassL = splitParts[i].bass[2 * slot];
                    const float bassR = splitParts[i].bass[2 * slot + 1];
                    const float share = k.cleanBass;
                    keptBass = share * 0.5f * (bassL + bassR);
                    feedL = inL + share * (bothL - inL - bassL);
                    feedR = inR + share * (bothR - inR - bassR);
                }

                ringL[wp] = feedL * smoothIn;
                ringR[wp] = feedR * smoothIn;

                float wetL = 0.0f;
                float wetR = 0.0f;
                for (std::size_t v = 0; v < k.activeVoices; ++v) {
                    const float gL = k.gainL[v];
                    const float gR = k.gainR[v];
                    if (gL != 0.0f)
                        wetL += gL * readCubic(ringL, ringMask, wp, k.delayL[v]);
                    if (gR != 0.0f)
                        wetR += gR * readCubic(ringR, ringMask, wp, k.delayR[v]);
                }

                if (k.warmBlend > 0.0f) {
                    const float normL = wetL * invZeroDecibels;
                    const float normR = wetR * invZeroDecibels;
                    const float satL = (normL / (1.0f + 0.14f * std::abs(normL))) * zeroDecibels;
                    const float satR = (normR / (1.0f + 0.14f * std::abs(normR))) * zeroDecibels;

                    const float v3L = satL - warm.lowL;
                    const float v1L = warmA1 * warm.bandL + warmA2 * v3L;
                    const float v2L = warm.lowL + warmA2 * warm.bandL + warmA3 * v3L;
                    warm.bandL = flushTiny(2.0f * v1L - warm.bandL);
                    warm.lowL = flushTiny(2.0f * v2L - warm.lowL);

                    const float v3R = satR - warm.lowR;
                    const float v1R = warmA1 * warm.bandR + warmA2 * v3R;
                    const float v2R = warm.lowR + warmA2 * warm.bandR + warmA3 * v3R;
                    warm.bandR = flushTiny(2.0f * v1R - warm.bandR);
                    warm.lowR = flushTiny(2.0f * v2R - warm.lowR);

                    wetL = wetL + k.warmBlend * (v2L - wetL);
                    wetR = wetR + k.warmBlend * (v2R - wetR);
                } else {
                    warm.clear();
                }

                const float chorusedL = k.dryGain * inL + k.wetGain * (keptBass + wetL);
                const float chorusedR = k.dryGain * inR + k.wetGain * (keptBass + wetR);

                if (amount >= 1.0f) {
                    blockL[idx] = chorusedL;
                    blockR[idx] = chorusedR;
                } else if (amount > 0.0f) {
                    blockL[idx] = rawL + amount * (chorusedL - rawL);
                    blockR[idx] = rawR + amount * (chorusedR - rawR);
                }

                wp = (wp + 1) & ringMask;

                const float energy = std::max({std::abs(inL), std::abs(inR), std::abs(wetL), std::abs(wetR),
                    std::abs(keptBass), warm.energy()});
                if (inL != 0.0f || inR != 0.0f || energy > silenceFloor) {
                    quiet = 0;
                } else if (quiet < framesUntilTailQuiet) {
                    ++quiet;
                    if (quiet >= framesUntilTailQuiet)
                        warm.clear();
                }
            }

            writePos[t] = wp;
            warmState[t] = warm;
            tailQuietFrames[t] = quiet;
            if (!isTrackUsed(t) && quiet < framesUntilTailQuiet)
                clearTrack(t);
        }
    }
}

void ChorusEffect::letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place)
{
    const int totalFrames = tracks.front().frames();
    if (totalFrames == 0)
        return;

    rounds.beginBlock(place);
    if (!isAnyUsed() && isSilent()) {
        quietFrames = framesUntilRest;
        freePhase = 0.0;
        return;
    }

    for (int done = 0; done < totalFrames; done += static_cast<int>(chunkFrames)) {
        const auto count = static_cast<std::size_t>(std::min(static_cast<int>(chunkFrames), totalFrames - done));
        std::array<FrameKnobs, chunkFrames> knobs;
        for (std::size_t i = 0; i < count; ++i) {
            const int frame = done + static_cast<int>(i);
            const bool isHeard = !place && hasInputSound(tracks, frame);
            knobs[i] = nextFrameKnobs(place, frame, isHeard);
        }
        processChunk(tracks, done, count, knobs);
    }

    if (!isAnyUsed()) {
        clearAllTracks();
        quietFrames = framesUntilRest;
        freePhase = 0.0;
    }
}

void ChorusEffect::turnDown(const std::array<float, trackCount>& gains)
{
    for (std::size_t t = 0; t < trackCapacity; ++t) {
        const float gain = gains[t];
        const std::size_t offset = t * ringSize;
        for (std::size_t i = 0; i < ringSize; ++i) {
            delayLeft[offset + i] *= gain;
            delayRight[offset + i] *= gain;
        }
        warmState[t].scale(gain);
        const std::size_t group = t / 4;
        const std::size_t laneBase = (t % 4) * 2;
        bassSplits[group].turnDown(laneBase, gain);
        bassSplits[group].turnDown(laneBase + 1, gain);
    }
}

void ChorusEffect::reset()
{
    clearAllTracks();
    isNew = true;
    isIn = false;
    stepFrames = 1.0;
    settings = asHeard(Chorus{});
    for (std::size_t track = 0; track < trackCapacity; ++track) {
        amountOf[track].jumpTo(0.0f);
        wetIn[track].jumpTo(0.0f);
    }
    splitOctaves.jumpTo(std::log2(static_cast<float>(ChorusBass::lowest)));
    set(settings);
    arrive();
    freePhase = 0.0;
    quietFrames = framesUntilRest;
}

void ChorusEffect::copyStateFrom(const ChorusEffect& other)
{
    isNew = other.isNew;
    isIn = other.isIn;
    stepFrames = other.stepFrames;
    settings = other.settings;
    amountOf = other.amountOf;
    wetIn = other.wetIn;
    depth = other.depth;
    stereo = other.stereo;
    mix = other.mix;
    warmBlend = other.warmBlend;
    cleanBass = other.cleanBass;
    splitOctaves = other.splitOctaves;
    voiceGain = other.voiceGain;
    voicePhase = other.voicePhase;
    voicePan = other.voicePan;
    rounds = other.rounds;
    roundLength = other.roundLength;
    freePhase = other.freePhase;
    phaseOffset = other.phaseOffset;
    changingClock = other.changingClock;
    quietFrames = other.quietFrames;

    const std::size_t sharedTracks = std::min(trackCapacity, other.trackCapacity);
    const std::size_t sharedRing = std::min(ringSize, other.ringSize);
    for (std::size_t t = 0; t < sharedTracks; ++t) {
        const std::size_t dstOffset = t * ringSize;
        const std::size_t srcOffset = t * other.ringSize;
        std::copy_n(other.delayLeft.begin() + static_cast<std::ptrdiff_t>(srcOffset),
            sharedRing,
            delayLeft.begin() + static_cast<std::ptrdiff_t>(dstOffset));
        std::copy_n(other.delayRight.begin() + static_cast<std::ptrdiff_t>(srcOffset),
            sharedRing,
            delayRight.begin() + static_cast<std::ptrdiff_t>(dstOffset));
        writePos[t] = other.writePos[t] & ringMask;
        tailQuietFrames[t] = other.tailQuietFrames[t];
        warmState[t] = other.warmState[t];
    }
    const std::size_t sharedSplits = std::min(bassSplits.size(), other.bassSplits.size());
    std::copy_n(other.bassSplits.begin(), sharedSplits, bassSplits.begin());
}

} // namespace iconsequence
