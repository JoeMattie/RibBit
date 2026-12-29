#include "synth/mix/Crushers.h"

#include "synth/instruments/Random.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace iconsequence {

namespace {

constexpr int allBits = 16;

/// Of the sound. Then it still has one step up and one down, and a gap between. With two thirds, a square wave would be
/// right between one step and two.
constexpr float largestStep = 0.7f;

constexpr float faintest = 0.00025f;       // -72 dB. Nothing quieter gets a step.
constexpr double secondsOfLoudest = 0.012; // As far as from one side of a low bass wave to the other.
constexpr double secondsUntilQuieter = 0.003;

// In hertz.
constexpr double darkestTone = 1000;
constexpr double brightestTone = 25000;
constexpr double letOutAbove = 10; // Every note, but no direct current.

constexpr double restSeconds = 0.2;

/// How much of a jump has come so many samples after it begins to show. It is a sinc that a cosine lets run out.
template <std::size_t count>
std::array<double, count + 1> shapeOfJump(double samples)
{
    constexpr double highest = 0.42; // Of the sample rate.
    constexpr int parts = 16;
    const double length = samples / static_cast<double>(count);
    std::array<double, count + 1> shape{};
    for (std::size_t place = 0; place < count; ++place) {
        double sum = 0;
        for (int part = 0; part < parts; ++part) {
            const double fromMiddle = length * (static_cast<double>(place) + (part + 0.5) / parts) - samples / 2;
            const double turn = 2 * std::numbers::pi * highest * fromMiddle; // Never 0, because the middle has no part.
            sum += std::sin(turn) / turn * std::cos(std::numbers::pi * fromMiddle / samples);
        }
        shape[place + 1] = shape[place] + sum;
    }
    for (double& value : shape)
        value /= shape.back();
    return shape;
}

/// The sound between `second` and `third`, on a curve that also goes by their neighbours.
float between(float first, float second, float third, float fourth, float way)
{
    const float bend = 2 * first - 5 * second + 4 * third - fourth;
    const float turn = 3 * (second - third) + fourth - first;
    return second + 0.5f * way * (third - first + way * (bend + way * turn));
}

float inSteps(float sound, float loudest, float steps)
{
    if (loudest < faintest)
        return 0;
    const float step = std::min(std::max(loudest, 1.0f) / steps, largestStep * loudest);
    return step * std::min(std::max(-steps, std::round(sound / step)), steps);
}

} // namespace

CrusherRates::CrusherRates(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , framesOfRest(static_cast<int>(restSeconds * sampleRateToUse))
    , framesOfPart(std::max(1, static_cast<int>(std::lround(secondsOfLoudest * sampleRateToUse / partsOfLoudness))))
    , louderLasts(static_cast<float>(std::exp(-1 / (secondsUntilQuieter * sampleRateToUse))))
    , stillStep(static_cast<float>(1 - std::exp(-2 * std::numbers::pi * letOutAbove / sampleRateToUse)))
    , jumps(&allJumps())
{
}

const CrusherRates::Jumps& CrusherRates::allJumps()
{
    static const Jumps all = [] {
        const auto shape = shapeOfJump<samplesOfJump * placesInSample>(samplesOfJump);
        Jumps made;
        for (std::size_t place = 0; place <= placesInSample; ++place)
            for (std::size_t sample = 0; sample < samplesOfJump; ++sample) {
                const double plain = sample >= samplesOfJump / 2 ? 1 : 0;
                made[place][sample] = static_cast<float>(shape[sample * placesInSample + place] - plain);
            }
        return made;
    }();
    return all;
}

CrusherRates::Jump CrusherRates::jumpAt(float early) const
{
    const float place = early * static_cast<float>(placesInSample);
    const std::size_t before = std::min(static_cast<std::size_t>(place), placesInSample - 1);
    const float way = place - static_cast<float>(before);
    const Jump& earlier = (*jumps)[before];
    const Jump& later = (*jumps)[before + 1];
    Jump jump;
    for (std::size_t sample = 0; sample < samplesOfJump; ++sample)
        jump[sample] = earlier[sample] + way * (later[sample] - earlier[sample]);
    return jump;
}

CrusherKnobs CrusherRates::knobsFor(int bits, int hertz, float jitter, float tone, float volume) const
{
    const double brightness = darkestTone * std::pow(brightestTone / darkestTone, static_cast<double>(tone) / 100);
    return {.framesPerHold = static_cast<float>(std::max(1.0, sampleRate / hertz)),
        .jitter = jitter / 100,
        .steps = bits < allBits ? static_cast<float>(1 << (bits - 1)) : 0.0f,
        .dull = tone < 100 ? static_cast<float>(std::exp(-2 * std::numbers::pi * brightness / sampleRate)) : 0.0f,
        .gain = std::pow(10.0f, volume / 20)};
}

/// The two sides of a track take their samples at the same moments, or a sound in the middle would get wide.
void Crushers::startAnew(std::size_t lane, const CrusherRates& rates)
{
    for (Ring* ring : {&past, &pastBass, &heldLater, &jumpsLater})
        for (Lanes& frame : *ring)
            frame[lane] = 0;
    for (Lanes* each : {&held, &loudest, &loudestInPart, &loudestBefore, &dulled, &still})
        (*each)[lane] = 0;
    for (Lanes& part : partsBefore)
        part[lane] = 0;
    split.turnDown(lane, 0);
    if (rests.awake(rates.framesOfRest)[lane ^ 1] == 0) {
        untilNext[lane / trackSides] = 2; // The first one is the first sample of the sound.
        framesInPart[lane / trackSides] = 0;
        partsDone[lane / trackSides] = 0;
        lateness[lane / trackSides] = 0;
        samplesTaken[lane / trackSides] = 0; // So a sound after a silence always gets the same jitter.
    }
}

void Crushers::beginPartOfLoudness(std::size_t track)
{
    Lanes& oldest = partsBefore[partsDone[track]++ % partsBefore.size()];
    framesInPart[track] = 0;
    for (std::size_t lane = trackSides * track; lane < trackSides * (track + 1); ++lane) {
        oldest[lane] = std::exchange(loudestInPart[lane], 0.0f);
        loudestBefore[lane] = 0;
        for (const Lanes& part : partsBefore)
            loudestBefore[lane] = std::max(loudestBefore[lane], part[lane]);
    }
}

/// Takes the next sample of a track, if its time has come. With jitter, two of them can fall into one frame.
void Crushers::hold(std::size_t track, const CrusherKnobs& knobs, const CrusherRates& rates)
{
    untilNext[track] -= 1;
    while (untilNext[track] <= 0)
        takeNext(track, knobs, rates);
}

void Crushers::takeNext(std::size_t track, const CrusherKnobs& knobs, const CrusherRates& rates)
{
    float& next = untilNext[track];
    const bool isEveryOne = knobs.framesPerHold == 1 && knobs.jitter == 0;
    const float early = isEveryOne ? 0.0f : std::min(-next, 1.0f);
    const std::size_t left = trackSides * track;
    const float loudestSide = std::max(loudest[left], loudest[left + 1]);
    CrusherRates::Jump jump{};
    if (!isEveryOne)
        jump = rates.jumpAt(early);
    for (std::size_t lane = left; lane < left + trackSides; ++lane) {
        const auto before = [&](std::size_t frames) { return past[at(now - frames)][lane]; };
        const float sound = early == 0 ? before(1) : between(before(3), before(2), before(1), before(0), 1 - early);
        const float taken = knobs.steps == 0 ? sound : inSteps(sound, loudestSide, knobs.steps);
        const float height = taken - held[lane];
        held[lane] = taken;
        for (std::size_t sample = 0; sample < jump.size(); ++sample)
            jumpsLater[at(now + sample)][lane] += height * jump[sample];
    }
    const auto chance = static_cast<float>(RandomStream().at(samplesTaken[track]++)); // From -1 to 1.
    const float lateBefore = std::exchange(lateness[track], 0.5f * knobs.jitter * chance);
    next = isEveryOne ? 1 : next + knobs.framesPerHold * (1 + lateness[track] - lateBefore);
}

// Where all lanes do the same, it works with copies, as in Tubes. So the compiler takes several of them at once.

void Crushers::divide(std::span<const Lanes> sounds, std::span<const CrusherKnobs> knobs, Divided& divided)
{
    if (std::ranges::none_of(knobs, [](const CrusherKnobs& knob) { return knob.cleanBass != 0; })) {
        split = {}; // What it still holds would be heard much later.
        std::ranges::copy(sounds, divided.crushed.begin());
        divided.bass.fill({});
        return;
    }
    std::array<Lanes, mostFrames> shares;
    std::array<BassSplit::Point, mostFrames> points;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        shares[frame].fill(knobs[frame].cleanBass);
        points[frame] = knobs[frame].split;
    }
    const std::size_t frames = sounds.size();
    std::array<BassSplit::Parts, mostFrames> parts;
    split.letThrough(sounds, std::span(shares).first(frames), std::span(points).first(frames),
        std::span(parts).first(frames));
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const Lanes sound = sounds[frame];
        const BassSplit::Parts part = parts[frame];
        const float share = knobs[frame].cleanBass;
        Lanes crushed;
        Lanes bass;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            bass[lane] = share * part.bass[lane];
            crushed[lane] = sound[lane] + share * (part.both[lane] - sound[lane]) - bass[lane];
        }
        divided.crushed[frame] = crushed;
        divided.bass[frame] = bass;
    }
}

void Crushers::followLoudness(const Lanes& sound, const CrusherRates& rates)
{
    for (std::size_t track = 0; track < framesInPart.size(); ++track) {
        if (framesInPart[track] >= rates.framesOfPart)
            beginPartOfLoudness(track);
        ++framesInPart[track];
    }
    const Lanes before = loudestBefore;
    Lanes inPart = loudestInPart;
    Lanes followed = loudest;
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        inPart[lane] = std::max(inPart[lane], std::abs(sound[lane]));
        followed[lane] = std::max(std::max(inPart[lane], before[lane]), rates.louderLasts * followed[lane]);
    }
    loudestInPart = inPart;
    loudest = followed;
}

void Crushers::letThrough(Stretch& stretch, std::span<const CrusherKnobs> knobs, const CrusherRates& rates)
{
    for (std::size_t start = 0; start < knobs.size();) {
        const std::size_t most = knobs.size() - start;
        std::array<Lanes, mostFrames> heard;
        const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, most),
            std::span(stretch.inside).subspan(start, most), heard, rates.framesOfRest,
            [&](std::size_t lane) { startAnew(lane, rates); });
        const Lanes awake = rests.awake(rates.framesOfRest);
        Divided divided;
        divide(std::span(heard).first(frames), knobs.subspan(start, frames), divided);
        for (std::size_t frame = 0; frame < frames; ++frame, ++now) {
            const CrusherKnobs knob = knobs[start + frame];
            const Lanes sound = heard[frame];
            const Lanes toCrush = divided.crushed[frame];
            past[at(now)] = toCrush;
            pastBass[at(now)] = divided.bass[frame];
            followLoudness(toCrush, rates);
            for (std::size_t track = 0; track < untilNext.size(); ++track)
                hold(track, knob, rates);
            heldLater[at(now + framesLate - 1)] = held;

            const Lanes before = stretch.sounds[start + frame];
            const Lanes inside = stretch.inside[start + frame];
            const Lanes amount = stretch.amounts[start + frame];
            const Lanes uncrushed = past[at(now - framesLate)];
            const Lanes bass = pastBass[at(now - framesLate)];
            const Lanes plain = heldLater[at(now)];
            const Lanes jumps = jumpsLater[at(now)];
            jumpsLater[at(now)] = {};
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const float crushed = plain[lane] + jumps[lane];
                dulled[lane] = crushed + knob.dull * (dulled[lane] - crushed);
                still[lane] += rates.stillStep * (dulled[lane] - still[lane]);
                const float through = knob.gain * (dulled[lane] - still[lane] + bass[lane]);
                const float clean = uncrushed[lane] + bass[lane];
                const float late = clean + amount[lane] * (through - clean);
                const float mixed = sound[lane] + inside[lane] * (awake[lane] * late - sound[lane]);
                result[lane] = inside[lane] != 0 ? mixed : before[lane];
            }
            stretch.sounds[start + frame] = result;
        }
        start += frames;
    }
}

bool Crushers::isSilent(const CrusherRates& rates) const
{
    return rests.isAllAtRest(rates.framesOfRest);
}

} // namespace iconsequence
