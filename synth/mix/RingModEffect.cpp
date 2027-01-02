#include "synth/mix/RingModEffect.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02;
constexpr double secondsUntilRest = 0.2;
constexpr double secondsOfTurn = 0.006;
constexpr double maxWobbleOctavesPerSecond = 300.0;
constexpr float maxWobbleOctaves = 2.0f;
constexpr double refFrequencyHz = 220.0;
constexpr double concertAHz = 440.0;
constexpr double concertAMidi = 69.0;
constexpr double minCarrierHz = 5.0;
constexpr double maxCarrierNormalized = 0.45;

HeardValue octavesOfFrequency(HeardValue frequency)
{
    const HeardValue hertz = withinRange<RingModFrequency>(frequency);
    return {static_cast<float>(std::log2(static_cast<double>(hertz.now) / refFrequencyHz)), hertz.slides};
}

HeardValue octavesOfTranspose(HeardValue transpose)
{
    const HeardValue semitones = withinRange<RingModTranspose>(transpose);
    return {semitones.now / 12.0f, semitones.slides};
}

float octavesOfMidiPitch(std::uint8_t midiPitch)
{
    // refFrequencyHz = 220 Hz = MIDI 57 (A3), one octave below A4 (MIDI 69 = 440 Hz).
    const double hertz = concertAHz * std::exp2((static_cast<double>(midiPitch) - concertAMidi) / 12.0);
    return static_cast<float>(std::log2(hertz / refFrequencyHz));
}

double withoutWholes(double share)
{
    return share - std::floor(share);
}

bool isAmountUsed(const SmoothGain& amount)
{
    return !amount.isStill() || amount.now() != 0.0f;
}

} // namespace

void RingModEffect::PitchLane::reset()
{
    pendingCount = 0;
    octaves = 0.0f;
}

void RingModEffect::PitchLane::enqueue(int framesLate, float octavesAboveRef)
{
    const int delay = std::max(framesLate, 0);
    if (pendingCount < maxPending) {
        pending[pendingCount++] = {delay, octavesAboveRef};
        return;
    }
    std::size_t victim = 0;
    for (std::size_t i = 1; i < maxPending; ++i)
        if (pending[i].framesUntil < pending[victim].framesUntil)
            victim = i;
    pending[victim] = {delay, octavesAboveRef};
}

void RingModEffect::PitchLane::step()
{
    if (pendingCount == 0)
        return;
    std::size_t keep = 0;
    for (std::size_t i = 0; i < pendingCount; ++i) {
        if (pending[i].framesUntil <= 0)
            octaves = pending[i].octaves;
        else
            pending[keep++] = {pending[i].framesUntil - 1, pending[i].octaves};
    }
    pendingCount = keep;
}

RingModEffect::RingModEffect(double sampleRateToUse) : RingModEffect(sampleRateToUse, false) {}

RingModEffect::RingModEffect(double sampleRateToUse, bool fadesIn)
    : sampleRate(sampleRateToUse > 0 ? sampleRateToUse : 48000.0)
    , moveFrames(static_cast<int>(moveSeconds * sampleRate))
    , framesUntilRest(static_cast<int>(secondsUntilRest * sampleRate))
    , mostWobbleOctPerFrame(static_cast<float>(maxWobbleOctavesPerSecond / sampleRate))
    , quietFrames(framesUntilRest)
    , rates(sampleRate)
{
    frequencyOct.jumpTo(octavesOfFrequency(settings.frequency).now);
    transposeOct.jumpTo(octavesOfTranspose(settings.transpose).now);
    wave.jumpTo(shareOf(withinRange<RingModWave>(settings.wave)).now);
    wobble.jumpTo(maxWobbleOctaves * shareOf(withinRange<RingModWobble>(settings.wobble)).now);
    mix.jumpTo(shareOf(withinRange<RingModMix>(settings.mix)).now);
    wBoth.jumpTo(settings.direction == RingMod::Direction::both ? 1.0f : 0.0f);
    wUp.jumpTo(settings.direction == RingMod::Direction::up ? 1.0f : 0.0f);
    wDown.jumpTo(settings.direction == RingMod::Direction::down ? 1.0f : 0.0f);
    followBlend.jumpTo(settings.followNotes ? 1.0f : 0.0f);
    roundLength = {.sync = settings.sync,
        .twelfths = settings.steps.twelfths(),
        .frames = sampleRate / static_cast<double>(withinRange<RingModSpeed>(settings.speed, 100).now),
        .isOfWholeSong = !settings.sync || settings.steps.twelfths() > StepLength::longest().twelfths(),
        .framesOfJump = secondsOfTurn * sampleRate};
    rounds.follow(roundLength);
    if (fadesIn)
        leave();
}

void RingModEffect::follow(const HeardRingMod& wanted, const Amounts& amounts, double stepFramesNow)
{
    stepFrames = stepFramesNow >= 1 ? stepFramesNow : 1;
    if (wanted != settings) {
        settings = wanted;
        frequencyOct.follow(octavesOfFrequency(wanted.frequency), moveFrames);
        transposeOct.follow(octavesOfTranspose(wanted.transpose), moveFrames);
        wave.follow(shareOf(withinRange<RingModWave>(wanted.wave)), moveFrames);
        const HeardValue wobbleShare = shareOf(withinRange<RingModWobble>(wanted.wobble));
        wobble.follow({maxWobbleOctaves * wobbleShare.now, wobbleShare.slides}, moveFrames);
        mix.follow(shareOf(withinRange<RingModMix>(wanted.mix)), moveFrames);
        wBoth.moveTo(wanted.direction == RingMod::Direction::both ? 1.0f : 0.0f, moveFrames);
        wUp.moveTo(wanted.direction == RingMod::Direction::up ? 1.0f : 0.0f, moveFrames);
        wDown.moveTo(wanted.direction == RingMod::Direction::down ? 1.0f : 0.0f, moveFrames);
        followBlend.moveTo(wanted.followNotes ? 1.0f : 0.0f, moveFrames);
        roundLength = {.sync = wanted.sync,
            .twelfths = wanted.steps.twelfths(),
            .frames = sampleRate / static_cast<double>(withinRange<RingModSpeed>(wanted.speed, 100).now),
            .isOfWholeSong = !wanted.sync || wanted.steps.twelfths() > StepLength::longest().twelfths(),
            .framesOfJump = secondsOfTurn * sampleRate};
        rounds.follow(roundLength);
    }
    if (!isAnyUsed() && isSilent())
        arrive();
    moveTo(amounts);
    isIn = true;
}

void RingModEffect::leave()
{
    if (!isIn && !isNew)
        return;
    moveTo({});
    isIn = false;
}

void RingModEffect::moveTo(const Amounts& amounts)
{
    for (std::size_t track = 0; track < trackCount; ++track) {
        const float amount = std::clamp(amounts[track].now, 0.0f, 1.0f);
        if (isNew)
            amountOf[track].jumpTo(amount);
        else
            amountOf[track].follow({amount, amounts[track].slides && isIn}, moveFrames);
    }
    isNew = false;
}

void RingModEffect::arrive()
{
    for (SmoothGain* value :
        {&frequencyOct, &transposeOct, &wave, &wobble, &mix, &wBoth, &wUp, &wDown, &followBlend})
        value->arrive();
    for (SmoothGain& amount : amountOf)
        amount.arrive();
    wobbleJumps = true;
    rounds.startAfresh();
}

void RingModEffect::startAfresh()
{
    rounds.startAfresh();
    restAll();
}

void RingModEffect::restAll()
{
    freeWobblePhase = 0.0;
    wobbleOct = 0.0f;
    wobbleJumps = true;
    quietFrames = framesUntilRest;
    carrierPhase.fill(0.0);
    for (PitchLane& lane : pitchLanes)
        lane.reset();
}

bool RingModEffect::isTrackUsed(std::size_t track) const
{
    return isAmountUsed(amountOf[track]);
}

bool RingModEffect::isAnyUsed() const
{
    return std::ranges::any_of(amountOf, isAmountUsed);
}

bool RingModEffect::goesByPlace() const
{
    return isAnyUsed() && (!wobble.isStill() || wobble.now() > 0.0f || settings.followNotes);
}

bool RingModEffect::isSilent() const
{
    return std::ranges::all_of(rows, [this](const RingModRow& row) { return row.isSilent(rates); });
}

bool RingModEffect::isAtRest() const
{
    if (!isSilent())
        return false;
    if (!isAnyUsed())
        return true;
    return quietFrames >= framesUntilRest && std::ranges::all_of(pitchLanes, &PitchLane::isAtRest);
}

bool RingModEffect::hasSound(const TrackBlocks& tracks, int frame) const
{
    const auto at = static_cast<std::size_t>(frame);
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (isTrackUsed(track) && !tracks[track].left.empty()
            && (tracks[track].left[at] != 0.0f || tracks[track].right[at] != 0.0f))
            return true;
    return false;
}

double RingModEffect::wobbleRoundSeconds() const
{
    const double frames = settings.sync ? settings.steps.of(stepFrames) : roundLength.frames;
    return std::max(frames / sampleRate, 0.04);
}

float RingModEffect::nextWobble(const std::optional<PlaceInPattern>& place, int frame, bool isHeard)
{
    const float depthOct = wobble.now();
    float aim = 0.0f;
    if (place) {
        const double waySign = place->direction == PlayDirection::forwards ? 1.0 : -1.0;
        const auto octAt = [&](const RoundsInSong::Moment& moment) {
            return depthOct * static_cast<float>(std::sin(2.0 * std::numbers::pi * waySign * moment.share));
        };
        const RoundsInSong::Place at = rounds.at(*place, frame);
        aim = octAt(at.now);
        if (at.over != 0.0 && at.next)
            aim = std::lerp(aim, octAt(*at.next), static_cast<float>(at.over));
        freeWobblePhase = withoutWholes(waySign * at.now.share + place->ticks.perFrame() / at.now.ticks);
        quietFrames = 0;
    } else {
        aim = depthOct * static_cast<float>(std::sin(2.0 * std::numbers::pi * freeWobblePhase));
        freeWobblePhase = withoutWholes(freeWobblePhase + 1.0 / (wobbleRoundSeconds() * sampleRate));
        quietFrames = isHeard ? 0 : std::min(quietFrames + 1, framesUntilRest);
        if (quietFrames >= framesUntilRest) {
            freeWobblePhase = 0.0;
            wobbleOct = 0.0f;
            wobbleJumps = true;
            return 0.0f;
        }
    }
    if (wobbleJumps || std::abs(aim - wobbleOct) <= mostWobbleOctPerFrame)
        wobbleOct = aim;
    else
        wobbleOct += std::copysign(mostWobbleOctPerFrame, aim - wobbleOct);
    wobbleJumps = false;
    return wobbleOct;
}

void RingModEffect::letThrough(
    const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, const Sidechains& sidechains)
{
    const int totalFrames = tracks.front().frames();
    if (totalFrames == 0)
        return;

    if (!isAnyUsed() && isSilent()) {
        rounds.beginBlock(place);
        restAll();
        return;
    }

    // While nothing sounds or rings, let free-running Wobble start cleanly at the next note's speed.
    bool blockHasSound = !isSilent();
    for (int frame = 0; !blockHasSound && frame < totalFrames; ++frame)
        blockHasSound = hasSound(tracks, frame);
    if (!blockHasSound)
        rounds.startAfresh();
    rounds.beginBlock(place);

    // Enqueue deterministic incoming note pitches (shifted by sidechains.framesLate if behind a late effect).
    for (std::size_t track = 0; track < trackCount; ++track) {
        const std::uint8_t midiPitch = sidechains.notes.pitch[track];
        if (midiPitch > 0) {
            pitchLanes[track].enqueue(sidechains.framesLate, octavesOfMidiPitch(midiPitch));
            // The note starts before its audio reaches us through lookahead.
            if (settings.followNotes)
                quietFrames = 0;
        }
    }

    std::array<bool, rowCountLocal> rowActive{};
    std::array<bool, trackCount> trackActive{};
    for (std::size_t row = 0; row < rowCountLocal; ++row) {
        bool active = !rows[row].isSilent(rates);
        for (std::size_t n = 0; n < tracksInRow; ++n) {
            const std::size_t track = row * tracksInRow + n;
            const bool used = isTrackUsed(track);
            trackActive[track] = used;
            active = active || used;
        }
        rowActive[row] = active;
    }

    const double maxCarrierHz = maxCarrierNormalized * sampleRate;

    for (int frame = 0; frame < totalFrames; ++frame) {
        const float freqOctNow = frequencyOct.next();
        const float transOctNow = transposeOct.next();
        const float waveNow = wave.next();
        wobble.next();
        const float mixNow = mix.next();
        const float wb = wBoth.next();
        const float wu = wUp.next();
        const float wd = wDown.next();
        const float followNow = followBlend.next();

        const bool isHeard = !place && (!isSilent() || hasSound(tracks, frame));
        const float wobOct = nextWobble(place, frame, isHeard);

        for (std::size_t track = 0; track < trackCount; ++track)
            pitchLanes[track].step();

        if (!place && quietFrames >= framesUntilRest && isSilent()) {
            restAll();
            for (std::size_t track = 0; track < trackCount; ++track)
                if (trackActive[track])
                    amountOf[track].next();
            continue;
        }

        // Fixed carrier increment when Follow notes is completely off.
        const bool perTrackCarrier = followNow > 0.0f;
        const double fixedPhaseInc = perTrackCarrier
            ? 0.0
            : std::clamp(
                  refFrequencyHz * std::exp2(static_cast<double>(freqOctNow + wobOct)), minCarrierHz, maxCarrierHz)
                / sampleRate;

        const auto f = static_cast<std::size_t>(frame);
        for (std::size_t row = 0; row < rowCountLocal; ++row) {
            if (!rowActive[row])
                continue;
            const std::size_t firstTrack = row * tracksInRow;
            Lanes sound{};
            Lanes effAmount{};
            for (std::size_t n = 0; n < tracksInRow; ++n) {
                const std::size_t track = firstTrack + n;
                const bool used = trackActive[track];
                const float sendAmount = used ? amountOf[track].next() : 0.0f;
                const float wetShare = sendAmount * mixNow;
                effAmount[2 * n] = effAmount[2 * n + 1] = wetShare;
                if (used && !tracks[track].left.empty()) {
                    sound[2 * n] = tracks[track].left[f];
                    sound[2 * n + 1] = tracks[track].right[f];
                }
            }

            Lanes heard{};
            const Lanes awake = rows[row].beginFrame(sound, effAmount, heard, rates);
            bool anyAwake = false;
            Lanes carrierC{};
            Lanes carrierS{};
            for (std::size_t n = 0; n < tracksInRow; ++n) {
                const std::size_t track = firstTrack + n;
                const bool trackAwake = awake[2 * n] != 0.0f || awake[2 * n + 1] != 0.0f;
                if (!trackAwake) {
                    carrierPhase[track] = 0.0;
                    continue;
                }
                anyAwake = true;
                double phaseInc = fixedPhaseInc;
                if (perTrackCarrier) {
                    const float targetOct =
                        std::lerp(freqOctNow, pitchLanes[track].octaves + transOctNow, followNow) + wobOct;
                    const double hz = std::clamp(
                        refFrequencyHz * std::exp2(static_cast<double>(targetOct)), minCarrierHz, maxCarrierHz);
                    phaseInc = hz / sampleRate;
                }
                const CarrierPair pair = rates.sampleCarrier(carrierPhase[track], waveNow, phaseInc);
                carrierPhase[track] = withoutWholes(carrierPhase[track] + phaseInc);
                carrierC[2 * n] = carrierC[2 * n + 1] = pair.c;
                carrierS[2 * n] = carrierS[2 * n + 1] = pair.s;
            }
            if (!anyAwake)
                continue;

            rows[row].processAwakeFrame(sound, heard, effAmount, awake, carrierC, carrierS, wb, wu, wd, rates);

            for (std::size_t n = 0; n < tracksInRow; ++n) {
                const std::size_t track = firstTrack + n;
                if (trackActive[track] && effAmount[2 * n] != 0.0f && !tracks[track].left.empty()) {
                    tracks[track].left[f] = sound[2 * n];
                    tracks[track].right[f] = sound[2 * n + 1];
                }
            }
        }
    }
}

void RingModEffect::turnDown(const std::array<float, trackCount>& gains)
{
    for (std::size_t row = 0; row < rowCountLocal; ++row)
        rows[row].turnDown(std::span<const float, tracksInRow>(gains.data() + row * tracksInRow, tracksInRow));
}

void RingModEffect::reset()
{
    *this = RingModEffect(sampleRate, false);
}

} // namespace iconsequence
