#include "synth/mix/FlangerEffect.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02;
constexpr double secondsUntilRest = 0.2;
constexpr double secondsOfTurn = 0.006;
constexpr double shortestLfoJump = 0.025; // Fast enough for 10 Hz LFO (max slope 62.8/s < 80/s), gentle on Sync toggle.
constexpr double throughZeroRefSeconds = 0.003;
constexpr float minDelayMs = 0.1f;
constexpr float maxDelayMs = 20.0f;
constexpr float defaultDelayMs = 1.5f;
constexpr float silenceThreshold = 1e-6f; // -120 dBFS relative to 0 dB level.
constexpr float tinyThreshold = 1e-18f;
constexpr float ceilingKnee = 1.6f;
constexpr float ceilingHeadroom = 0.6f; // C2-smooth tanh ceiling at 2.2 * 0 dB level.
constexpr double dcCutHz = 15.0;
constexpr double feedbackLpHz = 16000.0;
constexpr double twoPi = 2.0 * std::numbers::pi;

std::size_t nextPowerOfTwo(std::size_t value)
{
    std::size_t size = 16;
    while (size < value)
        size <<= 1;
    return size;
}

double withoutWholes(double share)
{
    return share - std::floor(share);
}

float softly(float way) noexcept
{
    return way * way * (3.0f - 2.0f * way);
}

float flushTiny(float sample) noexcept
{
    return (std::isfinite(sample) && std::abs(sample) >= tinyThreshold) ? sample : 0.0f;
}

/// Linear below `ceilingKnee`, C2-smoothly bounded strictly under `ceilingKnee + ceilingHeadroom` with slope in (0, 1].
float softCeiling(float sample) noexcept
{
    if (!std::isfinite(sample))
        return 0.0f;
    const float magnitude = std::abs(sample);
    if (magnitude <= ceilingKnee)
        return sample;
    const float excess = (magnitude - ceilingKnee) / ceilingHeadroom;
    const float limited = ceilingKnee + ceilingHeadroom * std::tanh(excess);
    return sample < 0.0f ? -limited : limited;
}

float moveToward(float current, float target, float mostStep) noexcept
{
    const float diff = target - current;
    if (std::abs(diff) <= mostStep)
        return target;
    return current + std::copysign(mostStep, diff);
}

float readCubic(const float* buffer, std::size_t writePos, std::size_t mask, float delaySamples) noexcept
{
    const float floored = std::floor(delaySamples);
    const auto whole = static_cast<std::size_t>(floored);
    const float frac = delaySamples - floored;
    const float ym1 = buffer[(writePos - (whole - 1)) & mask];
    const float y0 = buffer[(writePos - whole) & mask];
    const float y1 = buffer[(writePos - (whole + 1)) & mask];
    const float y2 = buffer[(writePos - (whole + 2)) & mask];
    const float c0 = y0;
    const float c1 = 0.5f * (y1 - ym1);
    const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

HeardValue delayLogOf(HeardValue delayMs)
{
    const HeardValue clamped = withinRange<FlangerDelay>(delayMs, 10);
    return {std::log2(clamped.now / defaultDelayMs), clamped.slides};
}

} // namespace

int FlangerEffect::throughZeroDelayFrames(double sampleRate)
{
    return std::max(8, static_cast<int>(std::lround(throughZeroRefSeconds * sampleRate)));
}

FlangerEffect::FlangerEffect(double sampleRateToUse) : FlangerEffect(sampleRateToUse, fullLevel) {}

FlangerEffect::FlangerEffect(double sampleRateToUse, float levelOfZero, bool singleTrack, bool fadesIn)
    : sampleRate(sampleRateToUse)
    , initialZeroDecibels(levelOfZero)
    , laneCount(singleTrack ? 1 : trackCount)
    , moveFrames(std::max(1, static_cast<int>(moveSeconds * sampleRateToUse)))
    , framesUntilRest(std::max(1, static_cast<int>(secondsUntilRest * sampleRateToUse)))
    , mostLfoPerFrame(static_cast<float>(2.0 / (shortestLfoJump * sampleRateToUse)))
    , refFrames(throughZeroDelayFrames(sampleRateToUse))
    , refMs(static_cast<float>(1000.0 * static_cast<double>(refFrames) / sampleRateToUse))
    , wetSize(nextPowerOfTwo(static_cast<std::size_t>(std::ceil(0.021 * sampleRateToUse)) + 8))
    , wetMask(wetSize - 1)
    , drySize(nextPowerOfTwo(static_cast<std::size_t>(refFrames) + 8))
    , dryMask(drySize - 1)
    , maxDelaySamples(static_cast<float>(wetSize - 4))
    , framesUntilSilent(static_cast<int>(wetSize) + 16)
    , dcR(static_cast<float>(std::exp(-twoPi * dcCutHz / sampleRateToUse)))
    , dcNorm(0.5f * (1.0f + dcR))
    , lpAlpha(static_cast<float>(1.0 - std::exp(-twoPi * std::min(feedbackLpHz, 0.36 * sampleRateToUse) / sampleRateToUse)))
    , restQuietFrames(framesUntilRest)
    , wetBuffers(laneCount * 2 * wetSize, 0.0f)
    , dryBuffers(laneCount * 2 * drySize, 0.0f)
{
    full.fill(levelOfZero);
    for (Lane& lane : lanes)
        lane.quietFrames = framesUntilSilent;

    depth.jumpTo(withinRange<FlangerDepth>(settings.depth).now / 100.0f);
    delayLog.jumpTo(delayLogOf(settings.delay).now);
    feedback.jumpTo(withinRange<FlangerFeedback>(settings.feedback).now / 100.0f);
    stereo.jumpTo(withinRange<FlangerStereo>(settings.stereo).now / 100.0f);
    mix.jumpTo(withinRange<FlangerMix>(settings.mix).now / 100.0f);
    tzBlend.jumpTo(settings.throughZero ? 1.0f : 0.0f);

    const float speedHz = withinRange<FlangerSpeed>(settings.speed, 100).now;
    roundLength = {.sync = settings.sync,
        .twelfths = settings.steps.twelfths(),
        .frames = sampleRate / static_cast<double>(speedHz),
        .isOfWholeSong = !settings.sync || settings.steps.twelfths() > StepLength::longest().twelfths(),
        .framesOfJump = secondsOfTurn * sampleRate};
    rounds.follow(roundLength);

    if (fadesIn)
        leave();
}

bool FlangerEffect::isTrackUsed(std::size_t track) const
{
    return !inside[track].isStill() || inside[track].now() != 0.0f;
}

void FlangerEffect::moveTo(const Amounts& amounts)
{
    for (std::size_t track = 0; track < laneCount; ++track) {
        const float amount = std::min(std::max(0.0f, amounts[track].now), 1.0f);
        const float isInside = amount != 0.0f ? 1.0f : 0.0f;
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

void FlangerEffect::follow(const HeardFlanger& wanted, const Amounts& amounts, double stepFramesNow)
{
    stepFrames = stepFramesNow >= 1.0 ? stepFramesNow : 1.0;
    if (wanted != settings) {
        settings = wanted;
        depth.follow(shareOf(withinRange<FlangerDepth>(wanted.depth)), moveFrames);
        delayLog.follow(delayLogOf(wanted.delay), moveFrames);
        const HeardValue fb = withinRange<FlangerFeedback>(wanted.feedback);
        feedback.follow({fb.now / 100.0f, fb.slides}, moveFrames);
        stereo.follow(shareOf(withinRange<FlangerStereo>(wanted.stereo)), moveFrames);
        mix.follow(shareOf(withinRange<FlangerMix>(wanted.mix)), moveFrames);
        tzBlend.moveTo(wanted.throughZero ? 1.0f : 0.0f, moveFrames);

        const float speedHz = withinRange<FlangerSpeed>(wanted.speed, 100).now;
        roundLength = {.sync = wanted.sync,
            .twelfths = wanted.steps.twelfths(),
            .frames = sampleRate / static_cast<double>(speedHz),
            .isOfWholeSong = !wanted.sync || wanted.steps.twelfths() > StepLength::longest().twelfths(),
            .framesOfJump = secondsOfTurn * sampleRate};
        rounds.follow(roundLength);
    }
    if (!isAnyUsed() && isSilent())
        arrive();
    moveTo(amounts);
    isIn = true;
}

void FlangerEffect::leave()
{
    if (!isIn && !isNew)
        return;
    moveTo({});
    isIn = false;
}

void FlangerEffect::arrive()
{
    for (SmoothGain* setting : {&depth, &delayLog, &feedback, &stereo, &mix, &tzBlend})
        setting->arrive();
    for (std::size_t track = 0; track < laneCount; ++track) {
        inside[track].arrive();
        amountOf[track].arrive();
        if (!isTrackUsed(track) && !lanes[track].isSilent(framesUntilSilent))
            clearLane(track);
    }
    lfoJumps = true;
    rounds.startAfresh();
}

void FlangerEffect::startAfresh()
{
    rounds.startAfresh();
    freePhase = 0.0;
    lfoL = 0.0f;
    lfoR = 0.0f;
    lfoJumps = true;
    restQuietFrames = framesUntilRest;
}

void FlangerEffect::clearLane(std::size_t track)
{
    Lane& lane = lanes[track];
    lane.dcX = {};
    lane.dcY = {};
    lane.lp = {};
    lane.wetWrite = 0;
    lane.dryWrite = 0;
    lane.quietFrames = framesUntilSilent;

    const std::size_t wetOffset = track * 2 * wetSize;
    std::fill_n(wetBuffers.data() + wetOffset, 2 * wetSize, 0.0f);
    const std::size_t dryOffset = track * 2 * drySize;
    std::fill_n(dryBuffers.data() + dryOffset, 2 * drySize, 0.0f);
}

void FlangerEffect::turnDown(const std::array<float, trackCount>& gains)
{
    for (std::size_t track = 0; track < laneCount; ++track) {
        full[track] *= gains[track];
        if (full[track] <= 0.0f && !lanes[track].isSilent(framesUntilSilent))
            clearLane(track);
    }
}

void FlangerEffect::reset()
{
    isNew = true;
    isIn = false;
    stepFrames = 1.0;
    settings = asHeard(Flanger{});
    full.fill(initialZeroDecibels);
    for (std::size_t track = 0; track < laneCount; ++track) {
        inside[track].jumpTo(0.0f);
        amountOf[track].jumpTo(0.0f);
        if (!lanes[track].isSilent(framesUntilSilent))
            clearLane(track);
    }
    depth.jumpTo(withinRange<FlangerDepth>(settings.depth).now / 100.0f);
    delayLog.jumpTo(delayLogOf(settings.delay).now);
    feedback.jumpTo(withinRange<FlangerFeedback>(settings.feedback).now / 100.0f);
    stereo.jumpTo(withinRange<FlangerStereo>(settings.stereo).now / 100.0f);
    mix.jumpTo(withinRange<FlangerMix>(settings.mix).now / 100.0f);
    tzBlend.jumpTo(settings.throughZero ? 1.0f : 0.0f);

    const float speedHz = withinRange<FlangerSpeed>(settings.speed, 100).now;
    roundLength = {.sync = settings.sync,
        .twelfths = settings.steps.twelfths(),
        .frames = sampleRate / static_cast<double>(speedHz),
        .isOfWholeSong = !settings.sync || settings.steps.twelfths() > StepLength::longest().twelfths(),
        .framesOfJump = secondsOfTurn * sampleRate};
    rounds.follow(roundLength);
    startAfresh();
}

void FlangerEffect::copyStateFrom(const FlangerEffect& other)
{
    if (laneCount != other.laneCount || wetSize != other.wetSize || drySize != other.drySize) {
        reset();
        return;
    }
    isNew = other.isNew;
    isIn = other.isIn;
    stepFrames = other.stepFrames;
    settings = other.settings;
    full = other.full;
    inside = other.inside;
    amountOf = other.amountOf;
    depth = other.depth;
    delayLog = other.delayLog;
    feedback = other.feedback;
    stereo = other.stereo;
    mix = other.mix;
    tzBlend = other.tzBlend;
    rounds = other.rounds;
    roundLength = other.roundLength;
    freePhase = other.freePhase;
    lfoL = other.lfoL;
    lfoR = other.lfoR;
    lfoJumps = other.lfoJumps;
    restQuietFrames = other.restQuietFrames;
    lanes = other.lanes;
    std::ranges::copy(other.wetBuffers, wetBuffers.begin());
    std::ranges::copy(other.dryBuffers, dryBuffers.begin());
}

bool FlangerEffect::isAnyUsed() const
{
    for (std::size_t track = 0; track < laneCount; ++track)
        if (isTrackUsed(track))
            return true;
    return false;
}

bool FlangerEffect::goesByPlace() const
{
    return isAnyUsed();
}

bool FlangerEffect::isSilent() const
{
    for (std::size_t track = 0; track < laneCount; ++track)
        if (!lanes[track].isSilent(framesUntilSilent))
            return false;
    return true;
}

bool FlangerEffect::isAtRest() const
{
    if (!isSilent())
        return false;
    if (!isAnyUsed())
        return true;
    return restQuietFrames >= framesUntilRest;
}

bool FlangerEffect::hasTrackSound(const TrackBlocks& tracks, int frame) const
{
    const auto at = static_cast<std::size_t>(frame);
    for (std::size_t track = 0; track < laneCount; ++track) {
        if (isTrackUsed(track) && !tracks[track].left.empty()
            && (tracks[track].left[at] != 0.0f || tracks[track].right[at] != 0.0f))
            return true;
    }
    return false;
}

void FlangerEffect::stepLfo(const std::optional<PlaceInPattern>& place, int frame, bool isHeard, float stereoNow)
{
    double aimL = 0.0;
    double aimR = 0.0;
    if (place) {
        const double waySign = place->direction == PlayDirection::forwards ? 1.0 : -1.0;
        const RoundsInSong::Place at = rounds.at(*place, frame);
        const double phaseL = withoutWholes(waySign * at.now.share);
        const double phaseR = withoutWholes(phaseL - 0.5 * static_cast<double>(stereoNow));
        aimL = std::sin(twoPi * phaseL);
        aimR = std::sin(twoPi * phaseR);
        if (at.over != 0.0 && at.next) {
            const double nextL = withoutWholes(waySign * at.next->share);
            const double nextR = withoutWholes(nextL - 0.5 * static_cast<double>(stereoNow));
            aimL = std::lerp(aimL, std::sin(twoPi * nextL), at.over);
            aimR = std::lerp(aimR, std::sin(twoPi * nextR), at.over);
        }
        freePhase = withoutWholes(phaseL + place->ticks.perFrame() / at.now.ticks);
        restQuietFrames = 0;
    } else {
        const double phaseL = freePhase;
        const double phaseR = withoutWholes(phaseL - 0.5 * static_cast<double>(stereoNow));
        aimL = std::sin(twoPi * phaseL);
        aimR = std::sin(twoPi * phaseR);
        const double roundFrames = std::max(1.0, settings.sync ? settings.steps.of(stepFrames) : roundLength.frames);
        freePhase = withoutWholes(freePhase + 1.0 / roundFrames);
        restQuietFrames = isHeard ? 0 : std::min(restQuietFrames + 1, framesUntilRest);
        if (restQuietFrames >= framesUntilRest) {
            freePhase = 0.0;
            lfoL = 0.0f;
            lfoR = 0.0f;
            lfoJumps = true;
            return;
        }
    }
    const auto targetL = static_cast<float>(aimL);
    const auto targetR = static_cast<float>(aimR);
    lfoL = lfoJumps ? targetL : moveToward(lfoL, targetL, mostLfoPerFrame);
    lfoR = lfoJumps ? targetR : moveToward(lfoR, targetR, mostLfoPerFrame);
    lfoJumps = false;
}

float FlangerEffect::classicDelaySamples(float baseMs, float depthShare, float lfo) const
{
    float delayMs = baseMs;
    if (depthShare > 0.0f) {
        const float lowMs = std::max(minDelayMs, baseMs * (1.0f - 0.88f * depthShare));
        const float highMs = std::min(maxDelayMs, baseMs + depthShare * (1.2f * baseMs + 2.5f));
        const float t = 0.5f * (1.0f + lfo);
        delayMs = lowMs * std::pow(highMs / lowMs, t);
    }
    return std::clamp(delayMs * 0.001f * static_cast<float>(sampleRate), 2.0f, maxDelaySamples);
}

float FlangerEffect::tzDelaySamples(float baseMs, float depthShare, float lfo) const
{
    float delayMs = refMs + baseMs;
    if (depthShare > 0.0f) {
        const float centerOffsetMs = (1.0f - depthShare) * baseMs;
        const float excursionMs = depthShare * (1.25f * baseMs + 1.5f);
        delayMs = std::clamp(refMs + centerOffsetMs + excursionMs * lfo, minDelayMs, maxDelayMs);
    }
    return std::clamp(delayMs * 0.001f * static_cast<float>(sampleRate), 2.0f, maxDelaySamples);
}

void FlangerEffect::letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place)
{
    const int totalFrames = tracks.front().frames();
    if (totalFrames == 0)
        return;

    rounds.beginBlock(place);

    // Clear any bypassed tracks whose 20 ms fade has completed so isSilent() never hangs on bypass.
    for (std::size_t track = 0; track < laneCount; ++track)
        if (!isTrackUsed(track) && !lanes[track].isSilent(framesUntilSilent))
            clearLane(track);

    if (!isAnyUsed() || (mix.isStill() && mix.now() == 0.0f && tzBlend.isStill() && tzBlend.now() == 0.0f)) {
        for (std::size_t track = 0; track < laneCount; ++track)
            if (!lanes[track].isSilent(framesUntilSilent))
                clearLane(track);
        startAfresh();
        return;
    }

    for (int done = 0; done < totalFrames; done += mostAtOnce)
        letThroughChunk(tracks, place, done, std::min(mostAtOnce, totalFrames - done));
}

void FlangerEffect::letThroughChunk(
    const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, int start, int frames)
{
    std::array<float, mostAtOnce> frameMix{};
    std::array<float, mostAtOnce> frameFb{};
    std::array<float, mostAtOnce> frameTz{};
    std::array<float, mostAtOnce> frameClassicL{};
    std::array<float, mostAtOnce> frameClassicR{};
    std::array<float, mostAtOnce> frameTzL{};
    std::array<float, mostAtOnce> frameTzR{};

    for (int i = 0; i < frames; ++i) {
        const auto idx = static_cast<std::size_t>(i);
        const float depthNow = depth.next();
        const float baseMs = defaultDelayMs * std::exp2(delayLog.next());
        const float fbNow = feedback.next();
        const float stereoNow = stereo.next();
        const float mixNow = mix.next();
        const float tzNow = tzBlend.next();

        const bool isHeard = !place && (!isSilent() || hasTrackSound(tracks, start + i));
        stepLfo(place, start + i, isHeard, stereoNow);

        frameMix[idx] = mixNow;
        frameFb[idx] = fbNow;
        frameTz[idx] = tzNow;
        if (tzNow < 1.0f) {
            frameClassicL[idx] = classicDelaySamples(baseMs, depthNow, lfoL);
            frameClassicR[idx] = stereoNow == 0.0f ? frameClassicL[idx] : classicDelaySamples(baseMs, depthNow, lfoR);
        }
        if (tzNow > 0.0f) {
            frameTzL[idx] = tzDelaySamples(baseMs, depthNow, lfoL);
            frameTzR[idx] = stereoNow == 0.0f ? frameTzL[idx] : tzDelaySamples(baseMs, depthNow, lfoR);
        }
    }

    const auto refOffset = static_cast<std::size_t>(refFrames);

    for (std::size_t track = 0; track < laneCount; ++track) {
        if (!isTrackUsed(track)) {
            if (!lanes[track].isSilent(framesUntilSilent))
                clearLane(track);
            continue;
        }
        if (tracks[track].left.empty())
            continue;

        Lane& lane = lanes[track];
        const StereoBlock block = tracks[track].part(start, frames);
        const float level = full[track];
        const float toFull = level > 0.0f ? 1.0f / level : 0.0f;

        float* wetL = wetBuffers.data() + track * 2 * wetSize;
        float* wetR = wetL + wetSize;
        float* dryL = dryBuffers.data() + track * 2 * drySize;
        float* dryR = dryL + drySize;

        for (int i = 0; i < frames; ++i) {
            const auto idx = static_cast<std::size_t>(i);
            const float rawIns = inside[track].next();
            const float amt = amountOf[track].next();
            if (rawIns == 0.0f && inside[track].isStill()) {
                if (!lane.isSilent(framesUntilSilent))
                    clearLane(track);
                continue;
            }

            const float rawL = std::isfinite(block.left[idx]) ? block.left[idx] : 0.0f;
            const float rawR = std::isfinite(block.right[idx]) ? block.right[idx] : 0.0f;
            const float inL = toFull * rawL;
            const float inR = toFull * rawR;
            const float inMag = std::max(std::abs(inL), std::abs(inR));

            if (inMag == 0.0f && lane.isSilent(framesUntilSilent))
                continue;

            const float ins = softly(rawIns);
            const float effMix = amt * frameMix[idx];
            const float fbGain = frameFb[idx];
            const float tz = frameTz[idx];

            // Read pure delayed dry sample BEFORE writing current frame for exact alignment with wetLine.
            const std::size_t dryRead = (lane.dryWrite - refOffset) & dryMask;
            const float dryDelL = dryL[dryRead];
            const float dryDelR = dryR[dryRead];
            dryL[lane.dryWrite] = inL;
            dryR[lane.dryWrite] = inR;
            lane.dryWrite = (lane.dryWrite + 1) & dryMask;

            float fbInL = 0.0f;
            float fbInR = 0.0f;
            float outL = inL;
            float outR = inR;

            if (tz == 0.0f) {
                const float wL = readCubic(wetL, lane.wetWrite, wetMask, frameClassicL[idx]);
                const float wR = readCubic(wetR, lane.wetWrite, wetMask, frameClassicR[idx]);
                fbInL = wL;
                fbInR = wR;
                outL = inL + effMix * (wL - inL);
                outR = inR + effMix * (wR - inR);
            } else if (tz == 1.0f) {
                const float wL = readCubic(wetL, lane.wetWrite, wetMask, frameTzL[idx]);
                const float wR = readCubic(wetR, lane.wetWrite, wetMask, frameTzR[idx]);
                fbInL = wL;
                fbInR = wR;
                outL = (1.0f - effMix) * dryDelL - effMix * wL;
                outR = (1.0f - effMix) * dryDelR - effMix * wR;
            } else {
                const float wcL = readCubic(wetL, lane.wetWrite, wetMask, frameClassicL[idx]);
                const float wcR = readCubic(wetR, lane.wetWrite, wetMask, frameClassicR[idx]);
                const float wtL = readCubic(wetL, lane.wetWrite, wetMask, frameTzL[idx]);
                const float wtR = readCubic(wetR, lane.wetWrite, wetMask, frameTzR[idx]);
                fbInL = wcL + tz * (wtL - wcL);
                fbInR = wcR + tz * (wtR - wcR);
                const float cOutL = inL + effMix * (wcL - inL);
                const float cOutR = inR + effMix * (wcR - inR);
                const float tOutL = (1.0f - effMix) * dryDelL - effMix * wtL;
                const float tOutR = (1.0f - effMix) * dryDelR - effMix * wtR;
                outL = cOutL + tz * (tOutL - cOutL);
                outR = cOutR + tz * (tOutR - cOutR);
            }

            // Strictly passive DC blocker + Nyquist damping + soft algebraic feedback ceiling.
            const auto filterFeedback = [&](std::size_t ch, float sample) {
                const float dc = dcNorm * (sample - lane.dcX[ch]) + dcR * lane.dcY[ch];
                lane.dcX[ch] = sample;
                lane.dcY[ch] = flushTiny(dc);
                lane.lp[ch] = flushTiny(lane.lp[ch] + lpAlpha * (lane.dcY[ch] - lane.lp[ch]));
                return lane.lp[ch];
            };
            const float fbFilteredL = filterFeedback(0, fbInL);
            const float fbFilteredR = filterFeedback(1, fbInR);

            wetL[lane.wetWrite] = softCeiling(inL + fbGain * fbFilteredL);
            wetR[lane.wetWrite] = softCeiling(inR + fbGain * fbFilteredR);
            lane.wetWrite = (lane.wetWrite + 1) & wetMask;

            if (effMix != 0.0f || tz != 0.0f) {
                const float finalL = ins == 1.0f ? outL : (inL + ins * (outL - inL));
                const float finalR = ins == 1.0f ? outR : (inR + ins * (outR - inR));
                block.left[idx] = level * finalL;
                block.right[idx] = level * finalR;
            }

            const float activity = std::max({inMag,
                std::abs(fbInL),
                std::abs(fbInR),
                std::abs(dryDelL),
                std::abs(dryDelR),
                std::abs(lane.lp[0]),
                std::abs(lane.lp[1]),
                std::abs(lane.dcY[0]),
                std::abs(lane.dcY[1])});
            if (activity >= silenceThreshold) {
                lane.quietFrames = 0;
            } else if (++lane.quietFrames >= framesUntilSilent) {
                clearLane(track);
            }
        }
    }
}

} // namespace iconsequence
